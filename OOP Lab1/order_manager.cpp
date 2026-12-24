#include "order_manager.h"
#include "placement_manager.h"
#include "null_logger.h"
#include <stdexcept>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <algorithm>

namespace {

std::string order_log_line(const Order& order) {
    std::ostringstream out;
    out << order;
    return out.str();
}

} // namespace

OrderManager::OrderManager(int max_orders, std::shared_ptr<logging::ILogger> logger)
    : turnover(0.0), max_active_orders(max_orders), next_order_id(1),
    logger_(logger ? std::move(logger) : std::make_shared<logging::NullLogger>()) {
}

OrderManager::~OrderManager() {
    for (auto& order : orders) {
        order->unsubscribe(this);
    }
}

void OrderManager::set_logger(std::shared_ptr<logging::ILogger> logger) {
    logger_ = logger ? std::move(logger) : std::make_shared<logging::NullLogger>();
}

void OrderManager::log_event(logging::LogLevel level, const std::string& source,
    const std::string& message) const {
    logger_->log(logging::LogEvent(level, source, message));
}

void OrderManager::set_warehouses(std::vector<std::shared_ptr<Warehouse>> main_whs,
    std::vector<std::shared_ptr<Warehouse>> pvz_whs) {
    main_warehouses = std::move(main_whs);
    pvz_warehouses = std::move(pvz_whs);
}

bool OrderManager::is_open_status(OrderStatus status) {
    return status != OrderStatus::ISSUED && status != OrderStatus::DELIVERED && status != OrderStatus::CANCELLED;
}

OperationResult OrderManager::validate_new_order(const std::shared_ptr<Customer>& customer,
    const std::vector<std::shared_ptr<OrderItem>>& items) const {
    if (!customer) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, "Не указан клиент");
    }
    if (items.empty()) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, "Заказ не содержит товаров");
    }
    int current_items_count = 0;
    int active_orders_count = 0;
    for (const auto& order : orders) {
        if (order->get_customer()->get_id() == customer->get_id() && is_open_status(order->get_status())) {
            active_orders_count++;
            current_items_count += order->get_total_quantity();
        }
    }
    int new_order_quantity = 0;
    for (const auto& item : items) new_order_quantity += item->get_quantity();
    if (current_items_count + new_order_quantity > 15) {
        return OperationResult::failure(OperationStatus::FAILED_BLOCKED, "Нельзя заказать больше 15 товаров суммарно");
    }
    if (active_orders_count >= max_active_orders) {
        return OperationResult::failure(OperationStatus::FAILED_BLOCKED, "Достигнут лимит активных заказов");
    }
    return OperationResult::success();
}

std::shared_ptr<Order> OrderManager::create_order(std::shared_ptr<Customer> customer,
    const std::vector<std::shared_ptr<OrderItem>>& items) {
    OperationResult check = validate_new_order(customer, items);
    if (!check.is_success()) throw std::runtime_error(check.message);

    // Номер заказа занимаем только после успешного создания (раньше next_order_id++ срабатывал до проверок)
    std::string order_id = "ORD-" + std::to_string(next_order_id);
    auto new_order = std::make_shared<Order>(order_id, customer);
    for (const auto& item : items) {
        item->set_order_id(order_id);
        new_order->add_item(item);
    }
    new_order->subscribe(this);
    orders.push_back(new_order);
    unique_customers.insert(customer->get_id());
    ++next_order_id;

    // Категория ORDER: создание заказа. Сообщение с operator<< строим только
    // если журнал включён (NullLogger не должен вызывать лишних вычислений).
    if (logger_->is_enabled()) {
        log_event(logging::LogLevel::INFO, logging::sources::ORDER,
            "order " + order_id + " created, status " + order_status_code(new_order->get_status()) +
            " | " + order_log_line(*new_order));
    }

    return new_order;
}

void OrderManager::on_order_event(const OrderEvent& event) {
    if (event.get_new_payment() == PaymentStatus::PAID && event.get_old_payment() != PaymentStatus::PAID) {
        for (const auto& order : orders) {
            if (order->get_id() == event.get_order_id()) {
                turnover += order->get_total_price();
                std::cout << "[Менеджер] Заказ " << event.get_order_id() << " ОПЛАЧЕН. Оборот: "
                    << std::fixed << std::setprecision(2) << turnover << " руб.\n";
                if (logger_->is_enabled()) {
                    log_event(logging::LogLevel::INFO, logging::sources::ORDER,
                        "order " + event.get_order_id() + ": payment status changed to " +
                        payment_status_code(event.get_new_payment()) + " | " + order_log_line(*order));
                }
                break;
            }
        }
    }

    if (event.get_new_payment() == PaymentStatus::REFUNDED && event.get_old_payment() == PaymentStatus::PAID) {
        for (const auto& order : orders) {
            if (order->get_id() == event.get_order_id()) {
                turnover -= order->get_total_price();
                std::cout << "[Менеджер] По заказу " << event.get_order_id() << " возврат средств. Оборот: "
                    << std::fixed << std::setprecision(2) << turnover << " руб.\n";
                if (logger_->is_enabled()) {
                    log_event(logging::LogLevel::INFO, logging::sources::ORDER,
                        "order " + event.get_order_id() + ": payment status changed to " +
                        payment_status_code(event.get_new_payment()) + " | " + order_log_line(*order));
                }
                break;
            }
        }
    }
    if (event.get_old_status() != event.get_new_status()) {
        std::cout << "[Менеджер] Заказ " << event.get_order_id()
            << " сменил статус на " << status_to_string(event.get_new_status()) << "\n";

        for (const auto& order : orders) {
            if (order->get_id() == event.get_order_id()) {
                if (logger_->is_enabled()) {
                    log_event(logging::LogLevel::INFO, logging::sources::ORDER,
                        "order " + event.get_order_id() + ": status changed to " +
                        order_status_code(event.get_new_status()) + " | " + order_log_line(*order));
                }
                sync_inventory(order);
                break;
            }
        }
    }
}

void OrderManager::sync_inventory(const std::shared_ptr<Order>& order) {
    if (!order) return;
    std::string order_id = order->get_id();
    OrderStatus status = order->get_status();

    std::shared_ptr<Warehouse> target_wh = nullptr;

    if ((status == OrderStatus::PENDING || status == OrderStatus::PACKED) && !main_warehouses.empty()) {
        target_wh = main_warehouses[0];
    }
    else if (status == OrderStatus::AT_PICKUP_POINT && !pvz_warehouses.empty()) {
        target_wh = pvz_warehouses[0];
    }

    if (target_wh) {
        for (auto& item : order->get_items()) {
            if (target_wh->find_cell_with_item(item) == nullptr) {
                try {
                    PlacementManager::place_item(*target_wh, item, false);
                }
                catch (const std::exception& e) {
                    target_wh->remove_order_items(order_id);
                    throw std::runtime_error("Не удалось переместить заказ (переполнение): " + std::string(e.what()));
                }
            }
        }
    }

    if (status != OrderStatus::PENDING && status != OrderStatus::PACKED) {
        for (auto& wh : main_warehouses) wh->remove_order_items(order_id);
    }
    if (status != OrderStatus::AT_PICKUP_POINT) {
        for (auto& wh : pvz_warehouses) wh->remove_order_items(order_id);
    }
}

double OrderManager::get_turnover() const { return turnover; }
int OrderManager::get_customer_count() const { return unique_customers.size(); }

int OrderManager::get_active_orders_count() const {
    int count = 0;
    for (const auto& o : orders) {
        if (o->get_status() != OrderStatus::ISSUED &&
            o->get_status() != OrderStatus::DELIVERED &&
            o->get_status() != OrderStatus::CANCELLED) {
            count++;
        }
    }
    return count;
}

int OrderManager::get_completed_orders_count() const {
    int count = 0;
    for (const auto& o : orders) {
        if (o->get_status() == OrderStatus::ISSUED || o->get_status() == OrderStatus::DELIVERED) {
            count++;
        }
    }
    return count;
}

int OrderManager::get_cancelled_orders_count() const {
    int count = 0;
    for (const auto& o : orders) {
        if (o->get_status() == OrderStatus::CANCELLED) {
            count++;
        }
    }
    return count;
}

int OrderManager::get_pvz_orders_count() const {
    int count = 0;
    for (const auto& o : orders) {
        if (o->get_status() == OrderStatus::AT_PICKUP_POINT || o->get_status() == OrderStatus::AT_POST_OFFICE) {
            count++;
        }
    }
    return count;
}

const std::vector<std::shared_ptr<Order>>& OrderManager::get_orders() const {
    return orders;
}

void OrderManager::print_stats() const {
    std::cout << "\n--- СТАТИСТИКА МАГАЗИНА ---\n";
    std::cout << "Всего заказов оформлено: " << orders.size() << "\n";
    std::cout << "Уникальных клиентов: " << unique_customers.size() << "\n";
    std::cout << "Активных заказов (в работе): " << get_active_orders_count() << "\n";
    std::cout << "Выполненных заказов (доставлено/выдано): " << get_completed_orders_count() << "\n";
    std::cout << "Отмененных заказов: " << get_cancelled_orders_count() << "\n";
    std::cout << "Заказов ожидают в ПВЗ/Почте: " << get_pvz_orders_count() << "\n";
    std::cout << "Общий оборот (оплачено): " << std::fixed << std::setprecision(2) << turnover << " руб.\n";
    std::cout << "---------------------------\n";
}
// ==========================================================
// Жизненный цикл заказа для лаб. 3
// ==========================================================

std::shared_ptr<Order> OrderManager::find_order(int number) const {
    const std::string wanted = "ORD-" + std::to_string(number);
    for (const auto& order : orders) {
        if (order->get_id() == wanted) return order;
    }
    return nullptr;
}

OperationResult OrderManager::confirm_payment(int number) {
    auto order = find_order(number);
    if (!order) return OperationResult::failure(OperationStatus::FAILED_NOT_FOUND, "Заказ " + std::to_string(number) + " не найден");
    if (order->get_status() != OrderStatus::PENDING || order->get_payment_status() != PaymentStatus::UNPAID) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE,
            "Оплатить можно только неоплаченный заказ в сборке (сейчас: " + status_to_string(order->get_status()) +
            ", " + payment_status_to_string(order->get_payment_status()) + ")");
    }
    OperationResult result = order->handleAction("pay");
    if (!result.is_success()) return result;
    return OperationResult::success("Заказ " + order->get_id() + " оплачен", number);
}

OperationResult OrderManager::pack_order(int number) {
    auto order = find_order(number);
    if (!order) return OperationResult::failure(OperationStatus::FAILED_NOT_FOUND, "Заказ " + std::to_string(number) + " не найден");
    if (order->get_payment_status() != PaymentStatus::PAID ||
        (order->get_status() != OrderStatus::PENDING && order->get_status() != OrderStatus::PACKED)) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE,
            "Упаковать можно только оплаченный заказ в сборке (сейчас: " +
            status_to_string(order->get_status()) + ", " +
            payment_status_to_string(order->get_payment_status()) + ")");
    }
    if (order->get_status() == OrderStatus::PACKED) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE,
            "Заказ " + order->get_id() + " уже упакован");
    }
    OperationResult result = order->handleAction("pack");
    if (!result.is_success()) return result;
    return OperationResult::success("Заказ " + order->get_id() + " упакован", number);
}

OperationResult OrderManager::ship_order(int number) {
    auto order = find_order(number);
    if (!order) return OperationResult::failure(OperationStatus::FAILED_NOT_FOUND, "Заказ " + std::to_string(number) + " не найден");
    if (order->get_payment_status() != PaymentStatus::PAID) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE, "Заказ " + order->get_id() + " не оплачен, отправка невозможна");
    }

    // Старый сценарий "оплатил -> ship" сохранён: перед отправкой заказ
    // автоматически проходит промежуточное состояние Packed.
    if (order->get_status() == OrderStatus::PENDING) {
        OperationResult packed = order->handleAction("pack");
        if (!packed.is_success()) return packed;
    }
    if (order->get_status() != OrderStatus::PACKED) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE,
            "Отправить можно только упакованный заказ (сейчас: " + status_to_string(order->get_status()) + ")");
    }
    OperationResult result = order->handleAction("ship");
    if (!result.is_success()) return result;
    return OperationResult::success("Заказ " + order->get_id() + " отправлен", number);
}

OperationResult OrderManager::deliver_order(int number) {
    auto order = find_order(number);
    if (!order) return OperationResult::failure(OperationStatus::FAILED_NOT_FOUND, "Заказ " + std::to_string(number) + " не найден");
    if (order->get_status() != OrderStatus::SHIPPED) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE,
            "Подтвердить получение можно только для отправленного заказа (сейчас: " +
            status_to_string(order->get_status()) + ")");
    }
    OperationResult result = order->handleAction("deliver");
    if (!result.is_success()) return result;
    return OperationResult::success("Заказ " + order->get_id() + " доставлен", number);
}

OperationResult OrderManager::cancel_order(int number) {
    auto order = find_order(number);
    if (!order) return OperationResult::failure(OperationStatus::FAILED_NOT_FOUND, "Заказ " + std::to_string(number) + " не найден");
    if (order->get_status() != OrderStatus::PENDING && order->get_status() != OrderStatus::PACKED) {
        return OperationResult::failure(OperationStatus::FAILED_BLOCKED,
            "Нельзя отменить заказ " + order->get_id() + " в статусе " + status_to_string(order->get_status()));
    }
    OperationResult result = order->handleAction("cancel");
    if (!result.is_success()) return result;
    return OperationResult::success("Заказ " + order->get_id() + " отменён", number);
}

OperationResult OrderManager::rollback_order(const std::string& order_id) {
    auto it = std::find_if(orders.begin(), orders.end(), [&](const std::shared_ptr<Order>& o) { return o->get_id() == order_id; });
    if (it == orders.end()) {
        return OperationResult::failure(OperationStatus::FAILED_NOT_FOUND, "Заказ " + order_id + " не найден для отката");
    }
    if ((*it)->get_status() != OrderStatus::PENDING || (*it)->get_payment_status() != PaymentStatus::UNPAID) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE, "Заказ " + order_id + " уже не новый, откат невозможен");
    }
    (*it)->unsubscribe(this);
    // Если откатываем последний выданный номер - возвращаем его, чтобы не было дыр в нумерации
    bool is_last = (order_id == "ORD-" + std::to_string(next_order_id - 1));
    orders.erase(it);
    if (is_last) --next_order_id;
    if (logger_->is_enabled()) {
        log_event(logging::LogLevel::WARNING, logging::sources::ORDER,
            "order " + order_id + ": rolled back (compensation)");
    }
    return OperationResult::success("Заказ " + order_id + " удалён (откат)");
}

bool OrderManager::has_active_order_with_product(const std::string& product_id) const {
    for (const auto& order : orders) {
        if (order->get_status() != OrderStatus::PENDING && order->get_status() != OrderStatus::PACKED) continue;
        for (const auto& item : order->get_items()) {
            if (item->get_product()->get_id() == product_id) return true;
        }
    }
    return false;
}

int OrderManager::get_reserved_units_count() const {
    int total = 0;
    for (const auto& order : orders) {
        if (order->get_status() == OrderStatus::PENDING || order->get_status() == OrderStatus::PACKED) {
            total += order->get_total_quantity();
        }
    }
    return total;
}

std::string OrderManager::get_orders_report() const {
    if (orders.empty()) return "Заказов пока нет.";
    std::ostringstream out;
    out << "=== ЗАКАЗЫ ===";
    for (const auto& order : orders) {
        out << "\n  " << order->get_id() << " | " << order->get_customer()->get_full_name()
            << " | " << status_to_string(order->get_status()) << " | " << payment_status_to_string(order->get_payment_status())
            << " | доставка: " << delivery_type_to_string(order->get_delivery_type())
            << " | итого: " << std::fixed << std::setprecision(0) << order->get_total_price() << " руб.\n    товары:";
        for (const auto& item : order->get_items()) {
            out << " " << item->get_product()->get_name() << " x" << item->get_quantity() << ";";
        }
    }
    return out.str();
}

std::string OrderManager::get_statistics_report() const {
    std::ostringstream out;
    out << "Заказов всего: " << orders.size() << "\n"
        << "  в работе: " << get_active_orders_count() << "\n"
        << "  доставлено/выдано: " << get_completed_orders_count() << "\n"
        << "  отменено: " << get_cancelled_orders_count() << "\n"
        << "  ожидают в ПВЗ/на почте: " << get_pvz_orders_count() << "\n"
        << "Уникальных клиентов: " << unique_customers.size() << "\n"
        << "Зарезервировано штук товара: " << get_reserved_units_count() << "\n"
        << "Оборот (оплачено): " << std::fixed << std::setprecision(0) << turnover << " руб.";
    return out.str();
}

std::vector<OrderData> OrderManager::snapshot_orders() const {
    std::vector<OrderData> result;
    result.reserve(orders.size());
    for (const auto& order : orders) {
        OrderData data;
        data.id = order->get_id();
        data.customer = order->get_customer() ? order->get_customer()->get_full_name() : "";
        data.status = order_status_code(order->get_status());
        data.paymentStatus = payment_status_code(order->get_payment_status());
        data.deliveryType = delivery_type_to_string(order->get_delivery_type());
        data.createdAt = order->get_created_at();
        data.appliedDiscounts = order->get_applied_discounts();
        data.discountAmount = order->get_discount_amount();
        data.freeDelivery = order->is_free_delivery_enabled();
        data.pendingCashback = order->get_pending_cashback();

        for (const auto& item : order->get_items()) {
            OrderItemData item_data;
            try {
                item_data.productId = std::stoi(item->get_product()->get_id());
            }
            catch (const std::exception&) {
                throw std::runtime_error("Снимок заказа " + order->get_id() +
                    ": у товара нечисловой id '" + item->get_product()->get_id() + "'");
            }
            item_data.quantity = item->get_quantity();
            item_data.priceAtOrder = item->get_product()->get_price().get_value();
            data.items.push_back(item_data);
        }
        result.push_back(std::move(data));
    }
    return result;
}

int OrderManager::get_next_order_id() const { return next_order_id; }
int OrderManager::get_max_active_orders() const { return max_active_orders; }

void OrderManager::set_max_active_orders(int max_orders) {
    max_active_orders = max_orders > 0 ? max_orders : 1;
}

void OrderManager::replace_orders(std::vector<std::shared_ptr<Order>> new_orders,
    std::set<std::string> new_unique_customers,
    int new_next_order_id, double new_turnover, int new_max_active_orders) {
    for (const auto& order : orders) {
        order->unsubscribe(this);
    }
    orders = std::move(new_orders);
    unique_customers = std::move(new_unique_customers);
    next_order_id = new_next_order_id > 0 ? new_next_order_id : 1;
    turnover = new_turnover;
    set_max_active_orders(new_max_active_orders);
}
