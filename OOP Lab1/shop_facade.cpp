#include "shop_facade.h"
#include <algorithm>
#include <exception>
#include <iomanip>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include "null_logger.h"
#include "product_io.h"
#include "shop_loader.h"
#include "shop_saver.h"
#include "simulation_controller.h"
#include "tokenizer.h"
#include "help_handler.h"
#include "add_product_handler.h"
#include "activate_discount_handler.h"
#include "change_price_handler.h"
#include "change_quantity_handler.h"
#include "move_product_handler.h"
#include "remove_product_handler.h"
#include "create_order_handler.h"
#include "cancel_order_handler.h"
#include "confirm_payment_handler.h"
#include "pack_order_handler.h"
#include "ship_order_handler.h"
#include "deliver_order_handler.h"
#include "set_logger_handler.h"
#include "set_format_handler.h"
#include "save_shop_handler.h"
#include "load_shop_handler.h"
#include "start_simulation_handler.h"
#include "next_turn_handler.h"
#include "end_simulation_handler.h"
#include "show_statistics_handler.h"
#include "show_products_handler.h"
#include "show_orders_handler.h"
#include "undo_handler.h"

namespace {

int parse_id(const std::string& text, const std::string& context) {
    try {
        size_t pos = 0;
        const int value = std::stoi(text, &pos);
        if (pos != text.size() || value <= 0) {
            throw std::invalid_argument("id");
        }
        return value;
    }
    catch (const std::exception&) {
        throw std::runtime_error(context + ": некорректный id '" + text + "'");
    }
}

std::pair<std::string, std::string> split_customer_name(const std::string& full_name) {
    const size_t space = full_name.find(' ');
    if (space == std::string::npos) return { full_name, "" };
    return { full_name.substr(0, space), full_name.substr(space + 1) };
}

} // namespace

ShopFacade::ShopFacade(WarehouseManager& warehouse_manager, ShopMediator& mediator,
    std::shared_ptr<logging::LoggingProxy> logger, bool simulationFacade)
    : warehouse_manager_(warehouse_manager), mediator_(mediator),
    logger_(logger ? std::static_pointer_cast<logging::ILogger>(logger) : std::make_shared<logging::NullLogger>()),
    log_proxy_(std::move(logger)), error_handler_(logger_), first_handler_(nullptr),
    simulationFacade_(simulationFacade) {
    build_chain();
}

ShopFacade::~ShopFacade() = default;

void ShopFacade::build_chain() {
    handlers_.push_back(std::make_unique<HelpHandler>(*this));
    handlers_.push_back(std::make_unique<AddProductHandler>(*this));
    handlers_.push_back(std::make_unique<ChangePriceHandler>(*this));
    handlers_.push_back(std::make_unique<ChangeQuantityHandler>(*this));
    handlers_.push_back(std::make_unique<MoveProductHandler>(*this));
    handlers_.push_back(std::make_unique<RemoveProductHandler>(*this));
    handlers_.push_back(std::make_unique<CreateOrderHandler>(*this));
    handlers_.push_back(std::make_unique<CancelOrderHandler>(*this));
    handlers_.push_back(std::make_unique<ConfirmPaymentHandler>(*this));
    handlers_.push_back(std::make_unique<PackOrderHandler>(*this));
    handlers_.push_back(std::make_unique<ShipOrderHandler>(*this));
    handlers_.push_back(std::make_unique<DeliverOrderHandler>(*this));
    handlers_.push_back(std::make_unique<ShowStatisticsHandler>(*this));
    handlers_.push_back(std::make_unique<ShowProductsHandler>(*this));
    handlers_.push_back(std::make_unique<ShowOrdersHandler>(*this));
    handlers_.push_back(std::make_unique<UndoHandler>(*this));
    handlers_.push_back(std::make_unique<SetLoggerHandler>(*this));
    handlers_.push_back(std::make_unique<SetFormatHandler>(*this));
    handlers_.push_back(std::make_unique<SaveShopHandler>(*this));
    handlers_.push_back(std::make_unique<LoadShopHandler>(*this));
    handlers_.push_back(std::make_unique<ActivateDiscountHandler>(*this));
    handlers_.push_back(std::make_unique<StartSimulationHandler>(*this));
    handlers_.push_back(std::make_unique<NextTurnHandler>(*this));
    handlers_.push_back(std::make_unique<EndSimulationHandler>(*this));

    for (size_t i = 0; i + 1 < handlers_.size(); ++i) {
        handlers_[i]->set_next(handlers_[i + 1].get());
    }
    first_handler_ = handlers_.front().get();
}

OperationResult ShopFacade::process_input(const std::string& input) {
    // Пока идёт симуляция, команды оператора из интерактивного фасада
    // маршрутизируются в текущую сессию ShopSystem::processAction().
    if (!simulationFacade_) {
        auto routed = Tokenizer::tokenize(input);
        if (routed.has_value() && !routed->empty()) {
            const std::string& first = routed->front();
            const bool control = first == "start_simulation" || first == "next_turn" ||
                first == "end_simulation";
            if (!control) {
                IShopSimulation* simulation = SimulationController::getInstance().getCurrent();
                if (simulation) return simulation->processAction(input);
            }
        }
    }

    // Категория USER: логируем само действие пользователя до его выполнения,
    // чтобы в журнал попали и команды управления логированием.
    if (!input.empty()) {
        logger_->log(logging::LogEvent(logging::LogLevel::INFO, logging::sources::USER, input));
    }

    auto tokens = Tokenizer::tokenize(input);
    if (!tokens.has_value()) {
        OperationResult failure = OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, "Незакрытая кавычка в команде");
        error_handler_.report_error("command", failure.message);
        return failure;
    }
    if (tokens->empty()) return OperationResult::success("");

    auto result = first_handler_->handle(*tokens);
    if (!result.has_value()) {
        OperationResult failure = OperationResult::failure(OperationStatus::FAILED_UNKNOWN_COMMAND,
            "Неизвестная команда '" + input + "'. Введите help для списка команд");
        error_handler_.report_error("command", failure.message);
        return failure;
    }
    if (!result->is_success()) {
        error_handler_.report_error("command", result->message);
    }
    return *result;
}

OperationResult ShopFacade::set_logger(const std::string& type, const std::string& file_path) {
    if (!log_proxy_) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE,
            "Подсистема логирования не подключена к фасаду");
    }
    try {
        log_proxy_->setLoggerFromString(type, file_path);
    }
    catch (const std::exception& error) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, error.what());
    }

    std::string description = "logger switched to " + log_proxy_->getLoggerType();
    if (!file_path.empty()) description += " (" + file_path + ")";
    logger_->log(logging::LogEvent(logging::LogLevel::INFO, logging::sources::USER, description));

    return OperationResult::success("Логгер переключён: " + log_proxy_->getLoggerType() +
        (file_path.empty() ? "" : " (" + file_path + ")"));
}

OperationResult ShopFacade::set_format(const std::string& type) {
    if (!log_proxy_) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE,
            "Подсистема логирования не подключена к фасаду");
    }
    try {
        log_proxy_->setFormatterFromString(type);
    }
    catch (const std::exception& error) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, error.what());
    }

    logger_->log(logging::LogEvent(logging::LogLevel::INFO, logging::sources::USER,
        "format switched to " + log_proxy_->getFormatterType()));
    return OperationResult::success("Формат логирования переключён: " + log_proxy_->getFormatterType());
}

OperationResult ShopFacade::execute_command(std::unique_ptr<Command> command) {
    if (!command) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, "Передана пустая команда");
    }
    OperationResult result = command->execute();
    if (result.is_success() && command->should_be_stored_in_history()) {
        history_.push(std::move(command));
    }
    return result;
}

OperationResult ShopFacade::undo_last() {
    return history_.undo();
}

size_t ShopFacade::get_history_size() const {
    return history_.size();
}

OperationResult ShopFacade::add_product(const std::string& type, const std::string& name, int price, int quantity) {
    OperationResult result = warehouse_manager_.add_product(type, name, price, quantity);
    if (result.is_success()) mediator_.on_product_added(result.entity_id);
    return result;
}

OperationResult ShopFacade::change_price(int id, int new_price) {
    OperationResult result = warehouse_manager_.change_price(id, new_price);
    if (result.is_success()) mediator_.on_product_changed(id);
    return result;
}

OperationResult ShopFacade::change_quantity(int id, int delta) {
    OperationResult result = warehouse_manager_.change_quantity(id, delta);
    if (result.is_success()) mediator_.on_product_changed(id);
    return result;
}

OperationResult ShopFacade::move_product(int id, int new_warehouse_id) {
    OperationResult result = warehouse_manager_.move_product(id, new_warehouse_id);
    if (result.is_success()) mediator_.on_product_changed(id);
    return result;
}

OperationResult ShopFacade::remove_product(int id) {
    OperationResult allowed = mediator_.can_remove_product(id);
    if (!allowed.is_success()) return allowed;

    OperationResult result = warehouse_manager_.remove_product(id);
    if (result.is_success()) mediator_.on_product_removed(id);
    return result;
}

OperationResult ShopFacade::list_products() {
    return warehouse_manager_.list_products();
}

std::shared_ptr<Product> ShopFacade::get_product_snapshot(int id) const {
    return warehouse_manager_.get_product_snapshot(id);
}

int ShopFacade::get_product_warehouse(int id) const {
    return warehouse_manager_.find_warehouse_id(id);
}

OperationResult ShopFacade::restore_product(const std::shared_ptr<Product>& snapshot, int warehouse_id) {
    OperationResult result = warehouse_manager_.restore_product(snapshot, warehouse_id);
    if (result.is_success()) mediator_.on_product_added(result.entity_id);
    return result;
}

OperationResult ShopFacade::create_order(const std::string& customer, const std::vector<OrderItemRequest>& items, DeliveryType delivery_type) {
    OperationResult result = mediator_.create_order(customer, items, delivery_type);
    if (result.is_success()) {
        auto order = mediator_.find_order(result.entity_id);
        if (order) {
            discounts_.apply_to(*order);
            if (!discounts_.active().empty()) {
                std::ostringstream total;
                total << std::fixed << std::setprecision(0) << order->get_total_price();
                result.message += "\n  [Скидки] " + discounts_.describe() +
                    "\n  Итого с учётом скидок: " + total.str() + " руб.";
            }
        }
    }
    return result;
}

OperationResult ShopFacade::cancel_order(int order_id) { return mediator_.cancel_order(order_id); }
OperationResult ShopFacade::confirm_payment(int order_id) { return mediator_.confirm_payment(order_id); }
OperationResult ShopFacade::pack_order(int order_id) { return mediator_.pack_order(order_id); }
OperationResult ShopFacade::ship_order(int order_id) { return mediator_.ship_order(order_id); }
OperationResult ShopFacade::deliver_order(int order_id) { return mediator_.deliver_order(order_id); }
OperationResult ShopFacade::list_orders() { return mediator_.list_orders(); }

OperationResult ShopFacade::get_statistics() {
    OperationResult result = mediator_.get_statistics();
    if (result.is_success()) {
        result.message += "\n\n" + discounts_.describe() + "\n" + settings_.describe();
    }
    return result;
}

std::string ShopFacade::discounts_description() const {
    return discounts_.describe();
}

std::string ShopFacade::settings_description() const {
    return settings_.describe();
}

std::shared_ptr<Order> ShopFacade::find_order(int order_id) const {
    return mediator_.find_order(order_id);
}

int ShopFacade::get_completed_orders_count() const {
    return mediator_.get_order_manager().get_completed_orders_count();
}

int ShopFacade::get_total_orders_count() const {
    return static_cast<int>(mediator_.get_order_manager().get_orders().size());
}

double ShopFacade::get_turnover() const {
    return mediator_.get_order_manager().get_turnover();
}

bool ShopFacade::has_available_stock() const {
    for (const auto& warehouse : warehouse_manager_.get_warehouses()) {
        for (const auto& item : warehouse->get_stock_items()) {
            if (item->get_quantity() > 0) return true;
        }
    }
    return false;
}

std::vector<int> ShopFacade::get_available_product_ids() const {
    std::set<int> ids;
    for (const auto& warehouse : warehouse_manager_.get_warehouses()) {
        for (const auto& item : warehouse->get_stock_items()) {
            if (item->get_quantity() <= 0) continue;
            try {
                ids.insert(std::stoi(item->get_product()->get_id()));
            }
            catch (const std::exception&) {
            }
        }
    }
    return std::vector<int>(ids.begin(), ids.end());
}

int ShopFacade::get_stock_quantity(int product_id) const {
    return warehouse_manager_.get_stock_quantity(product_id);
}

ShopMemento ShopFacade::createMemento() {
    ShopMemento memento;
    memento.version = 1;
    memento.savedAt = logging::LogEvent::getCurrentTimestamp();

    memento.warehousesData = warehouse_manager_.snapshot_warehouses();
    memento.warehouseStock = warehouse_manager_.snapshot_stock();
    memento.ordersData = mediator_.get_order_manager().snapshot_orders();
    memento.activeDiscounts = discounts_.all();
    memento.shopSettings = settings_.snapshot();
    memento.shopSettings.maxActiveOrders = mediator_.get_order_manager().get_max_active_orders();
    memento.customersData = mediator_.get_payment_system().snapshot_customers();
    memento.deliveryState = mediator_.get_delivery_service().snapshot_state();

    memento.nextProductId = warehouse_manager_.get_next_product_id();
    memento.nextOrderId = mediator_.get_order_manager().get_next_order_id();
    memento.nextCustomerNumber = mediator_.get_payment_system().get_next_customer_number();
    memento.turnover = mediator_.get_order_manager().get_turnover();

    // Каталог: объединяем товары со складов и снимки товаров из заказов.
    // Товар, удалённый со склада, но присутствующий в старом заказе, тоже сохраняется.
    std::map<int, ProductData> products;
    auto remember_product = [&](const Product& product) {
        const int id = parse_id(product.get_id(), "Снимок товара");
        products.emplace(id, product_io::to_data(product));
    };
    for (const auto& warehouse : warehouse_manager_.get_warehouses()) {
        for (const auto& item : warehouse->get_stock_items()) {
            remember_product(*item->get_product());
        }
    }
    for (const auto& order : mediator_.get_order_manager().get_orders()) {
        for (const auto& item : order->get_items()) {
            remember_product(*item->get_product());
        }
    }
    for (const auto& pair : products) {
        memento.productsData.push_back(pair.second);
        if (memento.nextProductId <= pair.first) memento.nextProductId = pair.first + 1;
    }

    for (const auto& order : memento.ordersData) {
        if (order.id.rfind("ORD-", 0) == 0) {
            try {
                const int number = std::stoi(order.id.substr(4));
                if (memento.nextOrderId <= number) memento.nextOrderId = number + 1;
            }
            catch (const std::exception&) {
            }
        }
    }
    for (const auto& customer : memento.customersData) {
        if (customer.id.rfind("CUST-", 0) == 0) {
            try {
                const int number = std::stoi(customer.id.substr(5));
                if (memento.nextCustomerNumber <= number) memento.nextCustomerNumber = number + 1;
            }
            catch (const std::exception&) {
            }
        }
    }

    return memento;
}

void ShopFacade::restore(const ShopMemento& memento) {
    if (memento.version != 1) {
        throw std::runtime_error("Неподдерживаемая версия снимка: " + std::to_string(memento.version));
    }
    if (memento.turnover < 0.0) {
        throw std::runtime_error("Снимок: отрицательный оборот магазина");
    }

    // ---------- 1. Проверяем и строим независимое новое состояние ----------
    ShopSettings new_settings;
    new_settings.restore(memento.shopSettings);

    DiscountRegistry new_discounts;
    new_discounts.restore(memento.activeDiscounts);

    if (!mediator_.get_delivery_service().validate_state(memento.deliveryState)) {
        throw std::runtime_error("Снимок: некорректное состояние службы доставки");
    }

    std::map<int, ProductData> products;
    for (const auto& data : memento.productsData) {
        const int id = parse_id(data.id, "Снимок товара");
        if (!products.emplace(id, data).second) {
            throw std::runtime_error("Снимок: повторяющийся id товара " + std::to_string(id));
        }
    }

    std::map<std::string, std::shared_ptr<Customer>> customers;
    std::set<std::string> customer_ids;
    for (const auto& data : memento.customersData) {
        if (data.fullName.empty()) throw std::runtime_error("Снимок: пустое имя клиента");
        if (data.walletBalance < 0.0) throw std::runtime_error("Снимок: отрицательный баланс клиента");
        if (data.bonusPoints < 0) throw std::runtime_error("Снимок: отрицательные бонусы клиента");
        if (data.id.empty()) throw std::runtime_error("Снимок: пустой id клиента");
        if (!customer_ids.insert(data.id).second) {
            throw std::runtime_error("Снимок: повторяющийся id клиента " + data.id);
        }
        const auto names = split_customer_name(data.fullName);
        auto customer = std::make_shared<Customer>(data.id, names.first, names.second, data.region);
        customer->add_funds(data.walletBalance);
        customer->add_bonus_points(data.bonusPoints);
        if (!customers.emplace(data.fullName, customer).second) {
            throw std::runtime_error("Снимок: повторяющийся клиент '" + data.fullName + "'");
        }
    }

    if (memento.warehousesData.empty()) {
        throw std::runtime_error("Снимок: нет ни одного склада");
    }
    std::vector<std::shared_ptr<Warehouse>> new_warehouses;
    std::vector<int> saved_next_item_number;
    new_warehouses.reserve(memento.warehousesData.size());
    for (size_t i = 0; i < memento.warehousesData.size(); ++i) {
        const auto& data = memento.warehousesData[i];
        if (data.id != static_cast<int>(i) + 1) {
            throw std::runtime_error("Снимок: склады должны идти с id 1..N без пропусков");
        }
        if (data.address.empty()) throw std::runtime_error("Снимок: пустой адрес склада");
        if (data.totalCells <= 0) throw std::runtime_error("Снимок: некорректная вместимость склада");
        auto warehouse = std::make_shared<Warehouse>(data.address, data.totalCells);
        warehouse->set_next_stock_item_number(data.nextStockItemNumber);
        new_warehouses.push_back(warehouse);
        saved_next_item_number.push_back(data.nextStockItemNumber);
    }

    std::vector<int> item_counters(new_warehouses.size(), 0);
    for (const auto& stock : memento.warehouseStock) {
        if (stock.warehouseId < 1 || stock.warehouseId > static_cast<int>(new_warehouses.size())) {
            throw std::runtime_error("Снимок: неверный warehouseId в остатках");
        }
        if (stock.quantity < 0) throw std::runtime_error("Снимок: отрицательный остаток товара");
        auto product_it = products.find(stock.productId);
        if (product_it == products.end()) {
            throw std::runtime_error("Снимок: остаток ссылается на неизвестный товар " +
                std::to_string(stock.productId));
        }
        auto product = product_io::from_data(product_it->second, stock.quantity);
        const int item_number = ++item_counters[stock.warehouseId - 1];
        new_warehouses[stock.warehouseId - 1]->restore_stock_item(product, stock.quantity, item_number);
    }
    for (size_t i = 0; i < new_warehouses.size(); ++i) {
        const int next_number = std::max(saved_next_item_number[i], item_counters[i] + 1);
        new_warehouses[i]->set_next_stock_item_number(next_number);
    }

    std::vector<std::shared_ptr<Order>> new_orders;
    std::set<std::string> unique_customers;
    std::set<std::string> order_ids;
    for (const auto& data : memento.ordersData) {
        if (data.id.empty()) throw std::runtime_error("Снимок: пустой id заказа");
        if (!order_ids.insert(data.id).second) {
            throw std::runtime_error("Снимок: повторяющийся заказ " + data.id);
        }
        auto customer_it = customers.find(data.customer);
        if (customer_it == customers.end()) {
            throw std::runtime_error("Снимок: заказ " + data.id + " ссылается на неизвестного клиента");
        }
        if (data.items.empty()) throw std::runtime_error("Снимок: заказ " + data.id + " без товаров");
        if (data.discountAmount < 0.0) throw std::runtime_error("Снимок: отрицательная скидка в заказе");
        if (data.pendingCashback < 0) throw std::runtime_error("Снимок: отрицательный cashback в заказе");

        auto order = std::make_shared<Order>(data.id, customer_it->second);
        int item_number = 1;
        for (const auto& item : data.items) {
            if (item.quantity <= 0) throw std::runtime_error("Снимок: неположительное количество в заказе");
            if (item.priceAtOrder < 0) throw std::runtime_error("Снимок: отрицательная цена в заказе");
            auto product_it = products.find(item.productId);
            if (product_it == products.end()) {
                throw std::runtime_error("Снимок: заказ ссылается на неизвестный товар " +
                    std::to_string(item.productId));
            }
            auto product = product_io::from_data(product_it->second, item.quantity);
            product->change_price(item.priceAtOrder);
            order->add_item(std::make_shared<OrderItem>(Warehouse::get_shop_seller_id(), data.id,
                item_number++, product, item.quantity));
        }

        OrderStatus status;
        if (!order_status_from_code(data.status, status)) {
            throw std::runtime_error("Снимок: неизвестный статус заказа '" + data.status + "'");
        }
        PaymentStatus payment_status;
        if (!payment_status_from_code(data.paymentStatus, payment_status)) {
            throw std::runtime_error("Снимок: неизвестный статус оплаты '" + data.paymentStatus + "'");
        }
        DeliveryType delivery_type;
        if (!delivery_type_from_string(data.deliveryType, delivery_type)) {
            throw std::runtime_error("Снимок: неизвестный способ доставки '" + data.deliveryType + "'");
        }

        order->set_status(status);
        order->set_payment_status(payment_status);
        order->synchronize_state();
        order->set_delivery(DeliveryService::make_strategy(delivery_type));
        order->set_free_delivery(data.freeDelivery);
        order->set_discount_amount(data.discountAmount);
        order->set_pending_cashback(data.pendingCashback);
        order->set_created_at(data.createdAt);
        for (const auto& discount : data.appliedDiscounts) order->add_applied_discount(discount);

        // Подписываем заранее: к моменту replace_orders список наблюдателей уже готов.
        order->subscribe(&mediator_.get_order_manager());
        unique_customers.insert(customer_it->second->get_id());
        new_orders.push_back(order);
    }

    // Активные заказы в сборке/упаковке физически лежат в ячейках главного склада.
    for (const auto& order : new_orders) {
        if (order->get_status() != OrderStatus::PENDING && order->get_status() != OrderStatus::PACKED) continue;
        for (const auto& item : order->get_items()) {
            new_warehouses.front()->restore_order_item(item);
        }
    }

    int next_product_id = memento.nextProductId > 0 ? memento.nextProductId : 1;
    int next_order_id = memento.nextOrderId > 0 ? memento.nextOrderId : 1;
    int next_customer_number = memento.nextCustomerNumber > 0 ? memento.nextCustomerNumber : 1;
    for (const auto& pair : products) next_product_id = std::max(next_product_id, pair.first + 1);
    for (const auto& order : new_orders) {
        if (order->get_id().rfind("ORD-", 0) == 0) {
            try {
                next_order_id = std::max(next_order_id, std::stoi(order->get_id().substr(4)) + 1);
            }
            catch (const std::exception&) {
            }
        }
    }
    for (const auto& pair : customers) {
        if (pair.second->get_id().rfind("CUST-", 0) == 0) {
            try {
                next_customer_number = std::max(next_customer_number,
                    std::stoi(pair.second->get_id().substr(5)) + 1);
            }
            catch (const std::exception&) {
            }
        }
    }

    // ---------- 2. Атомарная замена: все проверки и построение уже выполнены ----------
    warehouse_manager_.replace_state(std::move(new_warehouses), next_product_id);
    mediator_.get_payment_system().replace_accounts(std::move(customers), next_customer_number);

    const auto& restored_warehouses = warehouse_manager_.get_warehouses();
    std::vector<std::shared_ptr<Warehouse>> main_warehouses;
    std::vector<std::shared_ptr<Warehouse>> pvz_warehouses;
    if (restored_warehouses.size() >= 3) {
        main_warehouses = { restored_warehouses[0], restored_warehouses[1] };
        pvz_warehouses = { restored_warehouses[2] };
    }
    else if (restored_warehouses.size() == 2) {
        main_warehouses = { restored_warehouses[0] };
        pvz_warehouses = { restored_warehouses[1] };
    }
    else {
        main_warehouses = { restored_warehouses[0] };
    }
    mediator_.get_order_manager().set_warehouses(std::move(main_warehouses), std::move(pvz_warehouses));
    mediator_.get_order_manager().replace_orders(std::move(new_orders), std::move(unique_customers),
        next_order_id, memento.turnover, new_settings.get_max_active_orders());
    mediator_.get_delivery_service().restore_state(memento.deliveryState);

    const int max_active_orders = new_settings.get_max_active_orders();
    const std::string region = new_settings.get_region();
    discounts_ = std::move(new_discounts);
    settings_ = std::move(new_settings);
    mediator_.get_order_manager().set_max_active_orders(max_active_orders);
    mediator_.get_payment_system().set_default_region(region);

    history_.clear();
    std::set<int> catalog;
    for (const auto& pair : products) catalog.insert(pair.first);
    mediator_.reset_catalog(std::move(catalog));
}

OperationResult ShopFacade::save_shop(const std::string& filename) {
    try {
        ShopMemento memento = createMemento();
        ShopSaver saver;
        saver.save(memento, filename);
        logger_->log(logging::LogEvent(logging::LogLevel::INFO, logging::sources::SAVE,
            "shop state saved to " + filename + " (version 1, CRC32)"));
        return OperationResult::success("Состояние магазина сохранено в '" + filename + "'");
    }
    catch (const std::exception& error) {
        error_handler_.report_error("save", error.what());
        return OperationResult::failure(OperationStatus::FAILED_OTHER,
            "Не удалось сохранить состояние: " + std::string(error.what()));
    }
}

OperationResult ShopFacade::load_shop(const std::string& filename) {
    try {
        ShopLoader loader;
        ShopMemento memento = loader.load(filename);
        restore(memento);
        logger_->log(logging::LogEvent(logging::LogLevel::INFO, logging::sources::LOAD,
            "shop state loaded from " + filename + " (version " + std::to_string(memento.version) + ")"));
        return OperationResult::success("Состояние магазина загружено из '" + filename + "'");
    }
    catch (const std::exception& error) {
        error_handler_.report_error("load", error.what());
        return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS,
            "Не удалось загрузить состояние: " + std::string(error.what()));
    }
}

OperationResult ShopFacade::activate_discount(const std::string& type, int value) {
    try {
        DiscountData data;
        data.type = type;
        if (type == "percent") data.percent = value;
        else if (type == "cashback") data.cashbackRate = value;
        else if (type == "free_delivery") { /* value не используется */ }
        else {
            return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS,
                "Неизвестный тип скидки '" + type + "' (доступны: percent, cashback, free_delivery)");
        }
        discounts_.activate(data);
        return OperationResult::success("Скидка активирована: " + type);
    }
    catch (const std::exception& error) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, error.what());
    }
}
