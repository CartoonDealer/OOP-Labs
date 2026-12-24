#include "shop_mediator.h"
#include <cmath>
#include <map>
#include <sstream>
#include <stdexcept>
#include "null_logger.h"
#include "order.h"
#include "order_item.h"

namespace {

std::string money(double value) {
    return std::to_string(std::llround(value));
}

// id товара в Product хранится строкой; в магазине он числовой
bool parse_product_id(const std::string& text, int& out) {
    try {
        size_t pos = 0;
        out = std::stoi(text, &pos);
        return pos == text.size();
    }
    catch (...) {
        return false;
    }
}

OperationResult not_found_order(int number) {
    return OperationResult::failure(OperationStatus::FAILED_NOT_FOUND, "Заказ " + std::to_string(number) + " не найден");
}

} // namespace

ShopMediator::ShopMediator(WarehouseManager& warehouse_manager, OrderManager& order_manager,
    PaymentSystem& payment_system, DeliveryService& delivery_service,
    std::shared_ptr<logging::ILogger> logger)
    : warehouse_manager_(warehouse_manager), order_manager_(order_manager), payment_system_(payment_system),
    delivery_service_(delivery_service),
    logger_(logger ? std::move(logger) : std::make_shared<logging::NullLogger>()),
    products_added_(0), products_changed_(0), products_removed_(0) {
    // Посредник - точка сборки подсистем: передаём журнал дальше в менеджер заказов.
    order_manager_.set_logger(logger_);
}

void ShopMediator::set_logger(std::shared_ptr<logging::ILogger> logger) {
    logger_ = logger ? std::move(logger) : std::make_shared<logging::NullLogger>();
    order_manager_.set_logger(logger_);
}

void ShopMediator::log_event(logging::LogLevel level, const std::string& source,
    const std::string& message) const {
    logger_->log(logging::LogEvent(level, source, message));
}

OperationResult ShopMediator::call(const std::string& step, const std::function<OperationResult()>& action) const {
    try {
        return action();
    }
    catch (const std::invalid_argument& e) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, "Шаг '" + step + "' не выполнен: " + e.what());
    }
    catch (const std::exception& e) {
        return OperationResult::failure(OperationStatus::FAILED_OTHER, "Шаг '" + step + "' не выполнен: " + e.what());
    }
    catch (...) {
        return OperationResult::failure(OperationStatus::FAILED_OTHER, "Шаг '" + step + "' не выполнен: неизвестная ошибка");
    }
}

OperationResult ShopMediator::fail_with_rollback(const OperationResult& original, CompensationLog& log) const {
    const size_t steps = log.size();
    OperationResult rollback = log.run_all();
    std::string message = original.message;
    if (!rollback.is_success()) {
        message += "\n  [!] Откат выполнен не полностью. Не откачены шаги:" + rollback.message;
        // ALERT: состояние магазина могло остаться частично изменённым.
        log_event(logging::LogLevel::ALERT, logging::sources::ERROR_SOURCE,
            "rollback incomplete for step '" + original.message + "': " + rollback.message);
    }
    else if (steps > 0) {
        message += "\n  [Посредник] Выполненные шаги отменены (" + rollback.message + ")";
    }
    return OperationResult::failure(original.status, message);
}

// =============================================================
// Создание заказа
// =============================================================
OperationResult ShopMediator::create_order(const std::string& customer_name,
    const std::vector<OrderItemRequest>& requests, DeliveryType delivery_type) {

    // ---------- 1. Предусловия (состояние не меняется) ----------
    if (customer_name.empty()) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, "Не указан клиент");
    }
    if (requests.empty()) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, "Заказ не содержит товаров");
    }

    std::map<int, int> wanted; // одинаковые товары складываем
    for (const auto& request : requests) {
        if (request.quantity <= 0) {
            return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, "Количество товара в заказе должно быть больше 0");
        }
        wanted[request.product_id] += request.quantity;
    }

    std::shared_ptr<Customer> customer;
    std::vector<std::shared_ptr<OrderItem>> items;
    OperationResult prepared = call("подготовка заказа", [&]() {
        customer = payment_system_.get_or_open_account(customer_name); // идемпотентно, откат не нужен
        int item_number = 1;
        for (const auto& pair : wanted) {
            auto product = warehouse_manager_.find_by_id(pair.first);
            if (!product) {
                return OperationResult::failure(OperationStatus::FAILED_NOT_FOUND, "Товар с id " + std::to_string(pair.first) + " не найден");
            }
            int in_stock = warehouse_manager_.get_stock_quantity(pair.first);
            if (in_stock < pair.second) {
                return OperationResult::failure(OperationStatus::FAILED_INSUFFICIENT_STOCK,
                    "Недостаточно товара '" + product->get_name() + "': нужно " + std::to_string(pair.second) +
                    ", на складе " + std::to_string(in_stock));
            }
            // Позиция заказа хранит снимок товара: цена фиксируется на момент оформления
            std::shared_ptr<Product> snapshot(product->clone());
            snapshot->set_quantity(pair.second);
            items.push_back(std::make_shared<OrderItem>(Warehouse::get_shop_seller_id(), "", item_number++, snapshot, pair.second));
        }
        return OperationResult::success();
    });
    if (!prepared.is_success()) return prepared;

    OperationResult limits = call("проверка лимитов заказа", [&]() { return order_manager_.validate_new_order(customer, items); });
    if (!limits.is_success()) return limits;

    // Доступность доставки проверяем на черновике заказа, который нигде не регистрируется
    OperationResult availability = call("проверка доставки", [&]() {
        Order draft("DRAFT", customer);
        for (const auto& item : items) draft.add_item(item);
        std::string reason = delivery_service_.get_unavailability_reason(delivery_type, draft);
        if (!reason.empty()) return OperationResult::failure(OperationStatus::FAILED_UNAVAILABLE, reason);
        return OperationResult::success();
    });
    if (!availability.is_success()) return availability;

    // ---------- 2. Изменения с компенсациями ----------
    CompensationLog log;
    std::ostringstream trace;

    // 2.1. Резервируем товар на складе
    for (const auto& item : items) {
        int product_id = 0;
        parse_product_id(item->get_product()->get_id(), product_id);
        int quantity = item->get_quantity();

        OperationResult reserved = call("резерв товара", [&]() { return warehouse_manager_.change_quantity(product_id, -quantity); });
        if (!reserved.is_success()) return fail_with_rollback(reserved, log);
        log.add("вернуть на склад товар " + std::to_string(product_id) + " x" + std::to_string(quantity),
            [this, product_id, quantity]() { return warehouse_manager_.change_quantity(product_id, quantity); });
        trace << "\n  [Посредник -> Склад] " << reserved.message;
    }

    // 2.2. Регистрируем заказ
    std::shared_ptr<Order> order;
    OperationResult registered = call("регистрация заказа", [&]() {
        order = order_manager_.create_order(customer, items);
        return OperationResult::success();
    });
    if (!registered.is_success()) return fail_with_rollback(registered, log);
    const std::string order_id = order->get_id();
    log.add("удалить заказ " + order_id, [this, order_id]() { return order_manager_.rollback_order(order_id); });
    trace << "\n  [Посредник -> Заказы] Заказ " << order_id << " зарегистрирован";

    // 2.3. Размещаем позиции заказа в ячейках склада. Компенсацию заносим ДО шага: размещение может пройти частично
    log.add("снять позиции заказа " + order_id + " со склада",
        [this, order_id]() { return warehouse_manager_.remove_order_items(order_id); });
    OperationResult placed = call("размещение позиций заказа", [&]() {
        for (const auto& item : order->get_items()) {
            OperationResult one = warehouse_manager_.place_order_item(item);
            if (!one.is_success()) return one;
        }
        return OperationResult::success();
    });
    if (!placed.is_success()) return fail_with_rollback(placed, log);
    trace << "\n  [Посредник -> Склад] Позиции заказа размещены в ячейках сборки";

    // 2.4. Планируем доставку
    OperationResult scheduled = call("планирование доставки", [&]() { return delivery_service_.schedule_delivery(*order, delivery_type); });
    if (!scheduled.is_success()) return fail_with_rollback(scheduled, log);
    log.add("освободить доставку " + delivery_type_to_string(delivery_type),
        [this, delivery_type]() { return delivery_service_.release_delivery(delivery_type); });
    trace << "\n  [Посредник -> Доставка] " << scheduled.message;

    // 2.5. Запрашиваем оплату: проверяем баланс (списание - по confirm payment)
    double total = order->get_total_price();
    double balance = payment_system_.check_balance(customer);
    trace << "\n  [Посредник -> Оплата] Баланс клиента " << customer->get_full_name() << ": " << money(balance)
        << " руб., к оплате: " << money(total) << " руб.";
    if (balance < total) trace << " (средств пока недостаточно!)";

    log.clear(); // всё прошло, откатывать нечего
    int number = 0;
    parse_product_id(order_id.substr(4), number);
    return OperationResult::success("Заказ " + order_id + " создан, итого " + money(total) + " руб. Ожидает оплаты." + trace.str(), number);
}

// =============================================================
// Оплата
// =============================================================
OperationResult ShopMediator::confirm_payment(int order_number) {
    auto order = order_manager_.find_order(order_number);
    if (!order) return not_found_order(order_number);
    if (order->get_status() != OrderStatus::PENDING || order->get_payment_status() != PaymentStatus::UNPAID) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE,
            "Оплатить можно только неоплаченный заказ в сборке (сейчас: " + status_to_string(order->get_status()) +
            ", " + payment_status_to_string(order->get_payment_status()) + ")");
    }

    CompensationLog log;
    auto customer = order->get_customer();
    const double amount = order->get_total_price();

    OperationResult paid = call("списание денег", [&]() { return payment_system_.process_payment(customer, amount); });
    if (!paid.is_success()) return paid; // списания не было, откатывать нечего
    log.add("вернуть клиенту " + money(amount) + " руб.", [this, customer, amount]() { return payment_system_.refund(customer, amount); });

    OperationResult confirmed = call("смена статуса оплаты", [&]() { return order_manager_.confirm_payment(order_number); });
    if (!confirmed.is_success()) return fail_with_rollback(confirmed, log);

    log.clear();
    return OperationResult::success(confirmed.message + "\n  [Посредник -> Оплата] " + paid.message, order_number);
}

// =============================================================
// Отправка
// =============================================================
OperationResult ShopMediator::pack_order(int order_number) {
    OperationResult packed = call("упаковка заказа", [&]() { return order_manager_.pack_order(order_number); });
    return packed;
}

OperationResult ShopMediator::ship_order(int order_number) {
    auto order = order_manager_.find_order(order_number);
    if (!order) return not_found_order(order_number);

    const DeliveryType type = order->get_delivery_type();
    OperationResult shipped = call("отправка заказа", [&]() { return order_manager_.ship_order(order_number); });
    if (!shipped.is_success()) return shipped;

    // Статус уже изменён и вернуть заказ из доставки нельзя: сбой освобождения места только сообщаем
    OperationResult released = call("освобождение доставки", [&]() { return delivery_service_.release_delivery(type); });
    std::string message = shipped.message + "\n  [Посредник -> Доставка] заказ передан в доставку (" + delivery_type_to_string(type) + ")";
    if (!released.is_success()) {
        message += "\n  [!] " + released.message;
        log_event(logging::LogLevel::WARNING, logging::sources::ERROR_SOURCE,
            "order " + std::to_string(order_number) + ": delivery slot was not released: " + released.message);
    }
    return OperationResult::success(message, order_number);
}

// =============================================================
// Подтверждение получения (доставлен)
// =============================================================
OperationResult ShopMediator::deliver_order(int order_number) {
    auto order = order_manager_.find_order(order_number);
    if (!order) return not_found_order(order_number);
    OperationResult delivered = call("подтверждение получения", [&]() {
        return order_manager_.deliver_order(order_number);
    });
    return delivered;
}

// =============================================================
// Отмена
// =============================================================
OperationResult ShopMediator::cancel_order(int order_number) {
    auto order = order_manager_.find_order(order_number);
    if (!order) return not_found_order(order_number);
    if (order->get_status() != OrderStatus::PENDING && order->get_status() != OrderStatus::PACKED) {
        return OperationResult::failure(OperationStatus::FAILED_BLOCKED,
            "Нельзя отменить заказ " + order->get_id() + " в статусе " + status_to_string(order->get_status()));
    }
    // Единственное место выполнения побочных эффектов отмены: возврат оплаты,
    // возврат товара и освобождение доставки. Сюда нельзя попасть повторно:
    // OrderManager и терминальное состояние Cancelled отклоняют повторную отмену.

    // Предусловия компенсирующих действий проверяем ДО отмены: каждый товар должен быть на складе, чтобы вернуть остаток
    std::vector<std::pair<int, int>> to_restock;
    for (const auto& item : order->get_items()) {
        int product_id = 0;
        if (!parse_product_id(item->get_product()->get_id(), product_id) || !warehouse_manager_.find_by_id(product_id)) {
            return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE,
                "Нельзя отменить заказ: товар '" + item->get_product()->get_name() + "' уже удалён со склада, вернуть остаток некуда");
        }
        to_restock.emplace_back(product_id, item->get_quantity());
    }

    CompensationLog log;
    std::ostringstream trace;
    auto customer = order->get_customer();
    const double amount = order->get_total_price();
    const DeliveryType type = order->get_delivery_type();
    const bool was_paid = order->get_payment_status() == PaymentStatus::PAID;

    // 1. Возвращаем деньги (если платили) - обратимо, пока заказ не отменён
    if (was_paid) {
        OperationResult refunded = call("возврат денег", [&]() { return payment_system_.refund(customer, amount); });
        if (!refunded.is_success()) return refunded;
        log.add("снова списать " + money(amount) + " руб.", [this, customer, amount]() { return payment_system_.process_payment(customer, amount); });
        trace << "\n  [Посредник -> Оплата] " << refunded.message;
    }

    // 2. Отменяем заказ - точка невозврата
    OperationResult cancelled = call("отмена заказа", [&]() { return order_manager_.cancel_order(order_number); });
    if (!cancelled.is_success()) return fail_with_rollback(cancelled, log);
    log.clear();

    // 3. Дальше откатывать уже нечем: доводим до конца и собираем неудавшиеся шаги
    std::string leftovers;
    for (const auto& pair : to_restock) {
        OperationResult restocked = call("возврат остатка", [&]() { return warehouse_manager_.change_quantity(pair.first, pair.second); });
        if (restocked.is_success()) trace << "\n  [Посредник -> Склад] " << restocked.message;
        else leftovers += "\n    - возврат товара " + std::to_string(pair.first) + ": " + restocked.message;
    }
    OperationResult released = call("освобождение доставки", [&]() { return delivery_service_.release_delivery(type); });
    if (released.is_success()) trace << "\n  [Посредник -> Доставка] доставка отменена";
    else leftovers += "\n    - освобождение доставки: " + released.message;

    if (!leftovers.empty()) {
        log_event(logging::LogLevel::ERROR, logging::sources::ERROR_SOURCE,
            "order " + order->get_id() + " cancelled, but steps failed:" + leftovers);
        return OperationResult::failure(OperationStatus::FAILED_OTHER,
            "Заказ " + order->get_id() + " отменён, но не все шаги выполнены:" + leftovers + trace.str());
    }
    return OperationResult::success(cancelled.message + trace.str(), order_number);
}

// =============================================================
// Статистика, события, просмотр
// =============================================================
OperationResult ShopMediator::get_statistics() {
    std::ostringstream out;
    out << "=== СТАТИСТИКА МАГАЗИНА ===\n" << order_manager_.get_statistics_report() << "\n"
        << "Товаров в каталоге: " << known_products_.size() << " (событий склада: добавлено "
        << products_added_ << ", изменено " << products_changed_ << ", удалено " << products_removed_ << ")";
    return OperationResult::success(out.str());
}

void ShopMediator::on_product_added(int product_id) {
    known_products_.insert(product_id);
    ++products_added_;
}

void ShopMediator::on_product_changed(int product_id) {
    known_products_.insert(product_id);
    ++products_changed_;
}

void ShopMediator::on_product_removed(int product_id) {
    known_products_.erase(product_id);
    ++products_removed_;
}

OperationResult ShopMediator::can_remove_product(int product_id) const {
    if (order_manager_.has_active_order_with_product(std::to_string(product_id))) {
        return OperationResult::failure(OperationStatus::FAILED_RESERVED,
            "Товар " + std::to_string(product_id) + " зарезервирован под заказ в сборке, удалить нельзя");
    }
    return OperationResult::success();
}

OperationResult ShopMediator::list_orders() const {
    return OperationResult::success(order_manager_.get_orders_report());
}

OrderManager& ShopMediator::get_order_manager() {
    return order_manager_;
}

const OrderManager& ShopMediator::get_order_manager() const {
    return order_manager_;
}

PaymentSystem& ShopMediator::get_payment_system() {
    return payment_system_;
}

DeliveryService& ShopMediator::get_delivery_service() {
    return delivery_service_;
}

std::shared_ptr<Order> ShopMediator::find_order(int number) const {
    return order_manager_.find_order(number);
}

void ShopMediator::reset_catalog(std::set<int> product_ids) {
    known_products_ = std::move(product_ids);
    products_added_ = 0;
    products_changed_ = 0;
    products_removed_ = 0;
}
