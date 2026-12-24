#include "warehouse.h"
#include <stdexcept>
#include "placement_manager.h"

Warehouse::Warehouse(const std::string& address, int initial_cells)
    : address(address), total_cells(initial_cells), next_stock_item_number_(1) {
    if (initial_cells <= 0) throw std::invalid_argument("Вместимость склада должна быть больше 0");
}

std::string Warehouse::get_address() const { return address; }
int Warehouse::get_total_cells() const { return total_cells; }

void Warehouse::add_cells(int count) {
    if (count > 0) total_cells += count;
}

Cell& Warehouse::get_or_create_cell(Zone zone, int slot_number) {
    auto key = std::make_pair(zone, slot_number);
    auto it = cells.find(key);

    if (it == cells.end()) {
        auto new_cell = std::make_shared<Cell>(zone, slot_number);
        cells[key] = new_cell;
        return *new_cell;
    }
    return *(it->second);
}

size_t Warehouse::get_occupied_cells_count() const {
    size_t count = 0;
    for (const auto& pair : cells) {
        if (pair.first.first == Zone::INTERNAL) continue;
        if (!pair.second->is_empty()) count++;
    }
    return count;
}

int Warehouse::find_free_slot(Zone zone) const {
    if (zone == Zone::INTERNAL) return 1;

    for (int i = 1; i <= total_cells; ++i) {
        auto key = std::make_pair(zone, i);
        auto it = cells.find(key);
        if (it == cells.end() || it->second->is_empty()) {
            return i;
        }
    }
    return -1;
}

Cell* Warehouse::find_cell_with_item(std::shared_ptr<OrderItem> item) {
    for (auto& pair : cells) {
        if (pair.second->contains_item(item)) {
            return pair.second.get();
        }
    }
    return nullptr;
}

void Warehouse::remove_order_items(const std::string& order_id) {
    for (auto& pair : cells) {
        auto& cell = pair.second;
        std::vector<std::shared_ptr<OrderItem>> to_remove;

        for (auto it = cell->begin(); it != cell->end(); ++it) {
            if ((*it)->get_order_id() == order_id) {
                to_remove.push_back(*it);
            }
        }

        for (auto& item : to_remove) {
            cell->remove_item(item);
        }
    }
}

bool Warehouse::transfer_item(Warehouse& target_wh, std::shared_ptr<OrderItem> item, Zone target_zone, int target_slot) {
    if (!item) throw std::invalid_argument("Товар не может быть nullptr");

    if (target_zone != Zone::INTERNAL) {
        if (target_wh.get_occupied_cells_count() >= (size_t)target_wh.get_total_cells()) {
            auto key = std::make_pair(target_zone, target_slot);
            if (target_wh.cells.find(key) == target_wh.cells.end()) {
                throw std::overflow_error("На целевом складе нет свободных ячеек!");
            }
        }
    }

    auto target_key = std::make_pair(target_zone, target_slot);
    auto it_target = target_wh.cells.find(target_key);

    if (it_target != target_wh.cells.end()) {
        if (!it_target->second->can_accept(item)) {
            throw std::runtime_error("Целевая ячейка занята другим продавцом или заказом");
        }
    }

    Cell& target_cell = target_wh.get_or_create_cell(target_zone, target_slot);
    target_cell.add_item(item);

    Cell* source_cell = find_cell_with_item(item);
    if (source_cell) {
        source_cell->remove_item(item);
    }

    return true;
}
// ==========================================================
// Товарный уровень (лаб. 3)
// ==========================================================

std::vector<std::shared_ptr<OrderItem>> Warehouse::get_stock_items() const {
    std::vector<std::shared_ptr<OrderItem>> result;
    for (const auto& pair : cells) {
        for (auto it = pair.second->begin(); it != pair.second->end(); ++it) {
            auto item = *it;
            if (item->get_order_id().empty() && item->get_seller_id() == get_shop_seller_id()) {
                result.push_back(item);
            }
        }
    }
    return result;
}

std::shared_ptr<OrderItem> Warehouse::find_stock_item(int product_id) {
    const std::string wanted = std::to_string(product_id);
    for (auto& item : get_stock_items()) {
        if (item->get_product()->get_id() == wanted) return item;
    }
    return nullptr;
}

std::shared_ptr<Product> Warehouse::find_by_id(int product_id) {
    auto item = find_stock_item(product_id);
    return item ? item->get_product() : nullptr;
}

OperationResult Warehouse::add_product(const std::shared_ptr<Product>& product) {
    if (!product) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, "Товар не задан");
    }
    try {
        // Номер позиции увеличиваем только после успешного размещения (без побочных эффектов при отказе)
        auto item = std::make_shared<OrderItem>(get_shop_seller_id(), "", next_stock_item_number_,
            product, product->get_quantity().get_value());
        PlacementManager::place_item(*this, item, false);
        ++next_stock_item_number_;
        return OperationResult::success("Товар размещён: " + item->get_location(), 0);
    }
    catch (const std::exception& e) {
        return OperationResult::failure(OperationStatus::FAILED_UNAVAILABLE, std::string("Не удалось разместить товар: ") + e.what());
    }
}

OperationResult Warehouse::remove_product(int product_id) {
    auto item = find_stock_item(product_id);
    if (!item) {
        return OperationResult::failure(OperationStatus::FAILED_NOT_FOUND, "Товар с id " + std::to_string(product_id) + " не найден на складе");
    }
    Cell* cell = find_cell_with_item(item);
    if (!cell) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE, "Позиция товара не лежит ни в одной ячейке");
    }
    cell->remove_item(item);
    return OperationResult::success("Товар убран со склада", product_id);
}

OperationResult Warehouse::change_price(int product_id, int new_price) {
    auto product = find_by_id(product_id);
    if (!product) {
        return OperationResult::failure(OperationStatus::FAILED_NOT_FOUND, "Товар с id " + std::to_string(product_id) + " не найден");
    }
    if (new_price < 0) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, "Цена не может быть отрицательной");
    }
    int old_price = product->get_price().get_value();
    product->change_price(new_price);
    return OperationResult::success("Цена товара '" + product->get_name() + "': " +
        std::to_string(old_price) + " -> " + std::to_string(new_price) + " руб.", product_id);
}

OperationResult Warehouse::change_quantity(int product_id, int delta) {
    auto item = find_stock_item(product_id);
    if (!item) {
        return OperationResult::failure(OperationStatus::FAILED_NOT_FOUND, "Товар с id " + std::to_string(product_id) + " не найден");
    }
    int old_quantity = item->get_quantity();
    long long new_quantity = static_cast<long long>(old_quantity) + delta;
    // Предусловие проверяем ДО изменений, чтобы позиция и товар не разошлись
    if (new_quantity < 0) {
        return OperationResult::failure(OperationStatus::FAILED_INSUFFICIENT_STOCK,
            "Остаток товара '" + item->get_product()->get_name() + "' не может стать отрицательным (сейчас " +
            std::to_string(old_quantity) + " шт., изменение " + std::to_string(delta) + ")");
    }
    if (delta > 0) item->add_quantity(delta);
    else if (delta < 0) item->reduce_quantity(-delta);
    item->get_product()->set_quantity(item->get_quantity());
    return OperationResult::success("Остаток товара '" + item->get_product()->get_name() + "': " +
        std::to_string(old_quantity) + " -> " + std::to_string(item->get_quantity()) + " шт.", product_id);
}

OperationResult Warehouse::move_product(int product_id, Warehouse& target) {
    auto item = find_stock_item(product_id);
    if (!item) {
        return OperationResult::failure(OperationStatus::FAILED_NOT_FOUND, "Товар с id " + std::to_string(product_id) + " не найден");
    }
    if (&target == this) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE, "Товар уже находится на этом складе");
    }
    // Предусловие: на целевом складе есть место (проверяем до переноса)
    Zone zone = PlacementManager::determine_zone(item);
    if (target.find_free_slot(zone) == -1) {
        return OperationResult::failure(OperationStatus::FAILED_UNAVAILABLE, "На целевом складе нет свободных ячеек в зоне " + get_zone_prefix(zone));
    }
    try {
        PlacementManager::move_item(*this, target, item, item->get_quantity());
    }
    catch (const std::exception& e) {
        return OperationResult::failure(OperationStatus::FAILED_UNAVAILABLE, std::string("Не удалось переместить товар: ") + e.what());
    }
    return OperationResult::success("Товар '" + item->get_product()->get_name() + "' перемещён: " + item->get_location(), product_id);
}

OperationResult Warehouse::place_order_item(const std::shared_ptr<OrderItem>& item) {
    try {
        PlacementManager::place_item(*this, item, false);
        return OperationResult::success("Позиция заказа размещена: " + item->get_location());
    }
    catch (const std::exception& e) {
        return OperationResult::failure(OperationStatus::FAILED_UNAVAILABLE, std::string("Не удалось разместить позицию заказа: ") + e.what());
    }
}

OperationResult Warehouse::remove_order_items_checked(const std::string& order_id) {
    if (order_id.empty()) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, "Не указан id заказа");
    }
    remove_order_items(order_id);
    return OperationResult::success("Позиции заказа " + order_id + " сняты со склада");
}

std::ostream& operator<<(std::ostream& os, const Warehouse& warehouse) {
    os << "warehouse \"" << warehouse.address << "\" ["
        << warehouse.get_occupied_cells_count() << "/" << warehouse.total_cells << " cells]";
    return os;
}

void Warehouse::reset_state(const std::string& new_address, int new_total_cells, int next_item_number) {
    if (new_total_cells <= 0) {
        throw std::invalid_argument("Вместимость склада должна быть больше 0");
    }
    address = new_address;
    total_cells = new_total_cells;
    next_stock_item_number_ = next_item_number > 0 ? next_item_number : 1;
    cells.clear();
}

int Warehouse::get_next_stock_item_number() const {
    return next_stock_item_number_;
}

void Warehouse::set_next_stock_item_number(int number) {
    next_stock_item_number_ = number > 0 ? number : 1;
}

void Warehouse::restore_stock_item(const std::shared_ptr<Product>& product, int quantity, int item_number) {
    if (!product) throw std::invalid_argument("Восстановление склада: товар не задан");
    if (quantity < 0) throw std::invalid_argument("Восстановление склада: количество не может быть отрицательным");

    auto item = std::make_shared<OrderItem>(get_shop_seller_id(), "", item_number, product, quantity);
    Zone zone = PlacementManager::determine_zone(item);
    int slot = find_free_slot(zone);
    if (slot == -1) {
        throw std::runtime_error("Восстановление склада: нет свободной ячейки в зоне " + get_zone_prefix(zone));
    }
    get_or_create_cell(zone, slot).add_item(item);
}

void Warehouse::restore_order_item(const std::shared_ptr<OrderItem>& item) {
    if (!item) throw std::invalid_argument("Восстановление склада: позиция заказа не задана");
    Zone zone = PlacementManager::determine_zone(item);
    int slot = find_free_slot(zone);
    if (slot == -1) {
        throw std::runtime_error("Восстановление склада: нет свободной ячейки для заказа в зоне " + get_zone_prefix(zone));
    }
    get_or_create_cell(zone, slot).add_item(item);
}
