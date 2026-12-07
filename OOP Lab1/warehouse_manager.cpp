#include "warehouse_manager.h"
#include <algorithm>
#include <sstream>
#include <stdexcept>
#include "null_logger.h"

namespace {
long long numeric_id(const std::string& id) {
    try { return std::stoll(id); }
    catch (...) { return -1; }
}

std::string unit_word(int count) {
    return count == 1 ? "unit" : "units";
}
}

WarehouseManager::WarehouseManager(const std::vector<std::shared_ptr<Warehouse>>& warehouses,
    std::shared_ptr<logging::ILogger> logger)
    : warehouses_(warehouses), next_product_id_(1),
    logger_(logger ? std::move(logger) : std::make_shared<logging::NullLogger>()) {
    if (warehouses_.empty()) throw std::invalid_argument("Нужен хотя бы один склад");
}

void WarehouseManager::set_logger(std::shared_ptr<logging::ILogger> logger) {
    logger_ = logger ? std::move(logger) : std::make_shared<logging::NullLogger>();
}

void WarehouseManager::log_event(logging::LogLevel level, const std::string& source,
    const std::string& message) const {
    logger_->log(logging::LogEvent(level, source, message));
}

std::shared_ptr<Warehouse> WarehouseManager::get_warehouse(int warehouse_id) const {
    if (warehouse_id < 1 || warehouse_id > static_cast<int>(warehouses_.size())) return nullptr;
    return warehouses_[warehouse_id - 1];
}

int WarehouseManager::get_warehouse_count() const { return static_cast<int>(warehouses_.size()); }

const std::vector<std::shared_ptr<Warehouse>>& WarehouseManager::get_warehouses() const {
    return warehouses_;
}

int WarehouseManager::get_next_product_id() const {
    return next_product_id_;
}

std::vector<WarehouseData> WarehouseManager::snapshot_warehouses() const {
    std::vector<WarehouseData> result;
    result.reserve(warehouses_.size());
    for (size_t i = 0; i < warehouses_.size(); ++i) {
        WarehouseData data;
        data.id = static_cast<int>(i) + 1;
        data.address = warehouses_[i]->get_address();
        data.totalCells = warehouses_[i]->get_total_cells();
        data.nextStockItemNumber = warehouses_[i]->get_next_stock_item_number();
        result.push_back(data);
    }
    return result;
}

std::vector<WarehouseStockData> WarehouseManager::snapshot_stock() {
    std::vector<WarehouseStockData> result;
    for (size_t i = 0; i < warehouses_.size(); ++i) {
        for (const auto& item : warehouses_[i]->get_stock_items()) {
            int product_id = 0;
            try {
                product_id = std::stoi(item->get_product()->get_id());
            }
            catch (const std::exception&) {
                throw std::runtime_error("Снимок склада: у товара нечисловой id '" +
                    item->get_product()->get_id() + "'");
            }
            result.push_back({ static_cast<int>(i) + 1, product_id, item->get_quantity() });
        }
    }
    return result;
}

void WarehouseManager::replace_state(std::vector<std::shared_ptr<Warehouse>> warehouses,
    int next_product_id) {
    if (warehouses.empty()) {
        throw std::invalid_argument("Загрузка: нужен хотя бы один склад");
    }
    warehouses_ = std::move(warehouses);
    next_product_id_ = next_product_id > 0 ? next_product_id : 1;
}

int WarehouseManager::find_warehouse_id(int product_id) const {
    for (size_t i = 0; i < warehouses_.size(); ++i) {
        if (warehouses_[i]->find_stock_item(product_id)) return static_cast<int>(i) + 1;
    }
    return 0;
}

std::shared_ptr<Product> WarehouseManager::find_by_id(int product_id) const {
    for (const auto& warehouse : warehouses_) {
        auto product = warehouse->find_by_id(product_id);
        if (product) return product;
    }
    return nullptr;
}

std::shared_ptr<Product> WarehouseManager::get_product_snapshot(int product_id) const {
    auto product = find_by_id(product_id);
    if (!product) return nullptr;
    return std::shared_ptr<Product>(product->clone());
}

int WarehouseManager::get_stock_quantity(int product_id) const {
    for (const auto& warehouse : warehouses_) {
        auto item = warehouse->find_stock_item(product_id);
        if (item) return item->get_quantity();
    }
    return -1;
}

OperationResult WarehouseManager::add_product(const std::string& type, const std::string& name, int price, int quantity) {
    std::shared_ptr<Product> product;
    try {
        product = factory_.create_product(type, name, price, quantity);
    }
    catch (const std::invalid_argument& e) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, e.what());
    }

    // Id назначаем заранее, но счётчик двигаем только после успешного размещения
    const int id = next_product_id_;
    product->set_id(std::to_string(id));
    OperationResult placed = warehouses_.front()->add_product(product);
    if (!placed.is_success()) return placed;
    ++next_product_id_;

    // Категория WAREHOUSE: приём товара на склад.
    std::ostringstream log_message;
    log_message << *warehouses_.front() << ": received " << quantity << " " << unit_word(quantity)
        << " of " << *product;
    log_event(logging::LogLevel::INFO, logging::sources::WAREHOUSE, log_message.str());

    return OperationResult::success("Товар добавлен: [" + std::to_string(id) + "] " + product->get_category() + " | " +
        product->get_name() + " | " + std::to_string(price) + " руб. | " + std::to_string(quantity) + " шт. | " + placed.message, id);
}

OperationResult WarehouseManager::restore_product(const std::shared_ptr<Product>& snapshot, int warehouse_id) {
    if (!snapshot) return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, "Нет снимка товара");
    long long id = numeric_id(snapshot->get_id());
    if (id < 0) return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, "У товара нечисловой id");
    // Предусловия до изменения: id свободен, склад существует
    if (find_by_id(static_cast<int>(id))) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE, "Товар с id " + snapshot->get_id() + " уже существует");
    }
    auto warehouse = get_warehouse(warehouse_id);
    if (!warehouse) warehouse = warehouses_.front();

    std::shared_ptr<Product> copy(snapshot->clone());
    OperationResult placed = warehouse->add_product(copy);
    if (!placed.is_success()) return placed;
    next_product_id_ = std::max(next_product_id_, static_cast<int>(id) + 1);

    std::ostringstream log_message;
    log_message << *warehouse << ": restored " << copy->get_quantity().get_value() << " "
        << unit_word(copy->get_quantity().get_value()) << " of " << *copy << " (undo)";
    log_event(logging::LogLevel::INFO, logging::sources::WAREHOUSE, log_message.str());

    return OperationResult::success("Товар восстановлен: " + copy->get_name(), static_cast<int>(id));
}

OperationResult WarehouseManager::remove_product(int product_id) {
    int warehouse_id = find_warehouse_id(product_id);
    if (warehouse_id == 0) {
        return OperationResult::failure(OperationStatus::FAILED_NOT_FOUND, "Товар с id " + std::to_string(product_id) + " не найден");
    }
    auto warehouse = get_warehouse(warehouse_id);
    auto product = find_by_id(product_id);
    const int quantity = get_stock_quantity(product_id);

    OperationResult removed = warehouse->remove_product(product_id);
    if (!removed.is_success()) return removed;

    // Категория WAREHOUSE: списание товара со склада.
    if (product) {
        std::ostringstream log_message;
        log_message << *warehouse << ": wrote off " << quantity << " " << unit_word(quantity)
            << " of " << *product;
        log_event(logging::LogLevel::INFO, logging::sources::WAREHOUSE, log_message.str());
    }

    return OperationResult::success("Товар удалён: " + (product ? product->get_name() : std::to_string(product_id)), product_id);
}

OperationResult WarehouseManager::change_price(int product_id, int new_price) {
    int warehouse_id = find_warehouse_id(product_id);
    if (warehouse_id == 0) {
        return OperationResult::failure(OperationStatus::FAILED_NOT_FOUND, "Товар с id " + std::to_string(product_id) + " не найден");
    }
    auto product = find_by_id(product_id);
    const int old_price = product ? product->get_price().get_value() : 0;
    std::ostringstream product_before;
    if (product) product_before << *product;

    OperationResult result = get_warehouse(warehouse_id)->change_price(product_id, new_price);
    if (!result.is_success()) return result;

    // Категория PRICE: старая цена -> новая цена и кто изменил.
    if (product) {
        std::ostringstream log_message;
        log_message << "price change: " << product_before.str() << " old=" << old_price
            << " new=" << new_price << " (user: shop_operator)";
        log_event(logging::LogLevel::INFO, logging::sources::PRICE, log_message.str());
    }
    return result;
}

OperationResult WarehouseManager::change_quantity(int product_id, int delta) {
    int warehouse_id = find_warehouse_id(product_id);
    if (warehouse_id == 0) {
        return OperationResult::failure(OperationStatus::FAILED_NOT_FOUND, "Товар с id " + std::to_string(product_id) + " не найден");
    }
    auto warehouse = get_warehouse(warehouse_id);
    auto product = find_by_id(product_id);
    const int old_quantity = get_stock_quantity(product_id);

    OperationResult result = warehouse->change_quantity(product_id, delta);
    if (!result.is_success()) return result;

    // Категория WAREHOUSE: приём/отгрузка (в том числе резерв под заказ).
    if (product) {
        const int moved = delta >= 0 ? delta : -delta;
        std::ostringstream log_message;
        log_message << *warehouse << ": " << (delta >= 0 ? "received " : "shipped ") << moved
            << " " << unit_word(moved) << " of " << *product << " (stock " << old_quantity << " -> "
            << (old_quantity + delta) << ")";
        log_event(logging::LogLevel::INFO, logging::sources::WAREHOUSE, log_message.str());
    }
    return result;
}

OperationResult WarehouseManager::move_product(int product_id, int new_warehouse_id) {
    int source_id = find_warehouse_id(product_id);
    if (source_id == 0) {
        return OperationResult::failure(OperationStatus::FAILED_NOT_FOUND, "Товар с id " + std::to_string(product_id) + " не найден");
    }
    auto target = get_warehouse(new_warehouse_id);
    if (!target) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS,
            "Склада " + std::to_string(new_warehouse_id) + " не существует (доступны 1.." + std::to_string(warehouses_.size()) + ")");
    }
    auto source = get_warehouse(source_id);
    auto product = find_by_id(product_id);
    const int quantity = get_stock_quantity(product_id);

    OperationResult moved = source->move_product(product_id, *target);
    if (!moved.is_success()) return moved;

    // Категория WAREHOUSE: перемещение между складами.
    if (product) {
        std::ostringstream log_message;
        log_message << *source << ": moved " << quantity << " " << unit_word(quantity)
            << " of " << *product << " -> " << *target;
        log_event(logging::LogLevel::INFO, logging::sources::WAREHOUSE, log_message.str());
    }

    return OperationResult::success("Товар перемещён: склад " + std::to_string(source_id) + " -> склад " +
        std::to_string(new_warehouse_id) + " (" + moved.message + ")", product_id);
}

OperationResult WarehouseManager::list_products() const {
    struct Row { long long id; int warehouse_id; std::shared_ptr<OrderItem> item; };
    std::vector<Row> rows;
    for (size_t i = 0; i < warehouses_.size(); ++i) {
        for (auto& item : warehouses_[i]->get_stock_items()) {
            rows.push_back({ numeric_id(item->get_product()->get_id()), static_cast<int>(i) + 1, item });
        }
    }
    if (rows.empty()) return OperationResult::success("Склад пуст.");
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.id < b.id; });

    std::string text = "=== ТОВАРЫ НА СКЛАДЕ ===";
    for (const auto& row : rows) {
        auto product = row.item->get_product();
        text += "\n  [" + product->get_id() + "] " + product->get_category() + " | " + product->get_name() + " | " +
            std::to_string(product->get_price().get_value()) + " руб. | " + std::to_string(row.item->get_quantity()) +
            " шт. | склад " + std::to_string(row.warehouse_id) + " (" + row.item->get_location() + ")";
    }
    return OperationResult::success(text);
}

OperationResult WarehouseManager::place_order_item(const std::shared_ptr<OrderItem>& item) {
    return warehouses_.front()->place_order_item(item);
}

OperationResult WarehouseManager::remove_order_items(const std::string& order_id) {
    for (const auto& warehouse : warehouses_) {
        OperationResult removed = warehouse->remove_order_items_checked(order_id);
        if (!removed.is_success()) return removed;
    }
    return OperationResult::success("Позиции заказа " + order_id + " сняты со складов");
}
