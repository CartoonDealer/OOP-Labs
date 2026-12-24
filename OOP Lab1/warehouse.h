#pragma once
#include <map>
#include <memory>
#include <ostream>
#include <utility>
#include <string>
#include "cell.h"
#include "warehouse_iterator.h"
#include "zone.h"
#include "types.h"
#include <vector>

class Warehouse {
private:
    std::map<std::pair<Zone, int>, std::shared_ptr<Cell>> cells;
    std::string address;
    int total_cells;
    int next_stock_item_number_; // номера позиций остатка, назначаются после успешного размещения

public:
    explicit Warehouse(const std::string& address = "Не указан", int initial_cells = 10);

    std::string get_address() const;
    int get_total_cells() const;
    void add_cells(int count);

    Cell& get_or_create_cell(Zone zone, int slot_number);
    size_t get_occupied_cells_count() const;

    int find_free_slot(Zone zone) const;

    Cell* find_cell_with_item(std::shared_ptr<OrderItem> item);
    bool transfer_item(Warehouse& target_wh, std::shared_ptr<OrderItem> item, Zone target_zone, int target_slot);

    void remove_order_items(const std::string& order_id);

    // ---- Товарный уровень (лаб. 3) ----
    // Остаток товара магазина хранится как OrderItem без order_id (продавец "Магазин") в ячейках склада.
    // Источник истины по количеству - OrderItem; Product::quantity подтягивается к нему при каждом изменении.
    static const char* get_shop_seller_id() { return "Магазин"; }

    std::shared_ptr<OrderItem> find_stock_item(int product_id);
    std::shared_ptr<Product> find_by_id(int product_id);
    std::vector<std::shared_ptr<OrderItem>> get_stock_items() const;

    OperationResult add_product(const std::shared_ptr<Product>& product);
    OperationResult remove_product(int product_id);
    OperationResult change_price(int product_id, int new_price);
    OperationResult change_quantity(int product_id, int delta);
    OperationResult move_product(int product_id, Warehouse& target);

    // Позиции заказа (с order_id) в ячейках: размещение при резерве и снятие при откате
    OperationResult place_order_item(const std::shared_ptr<OrderItem>& item);
    OperationResult remove_order_items_checked(const std::string& order_id);

    WarehouseIterator begin() { return WarehouseIterator(cells.begin()); }
    WarehouseIterator end() { return WarehouseIterator(cells.end()); }

    // ---- Восстановление состояния из снимка (лаб. 5) ----
    // Очищает склад и задаёт метаданные; используется при загрузке.
    void reset_state(const std::string& new_address, int new_total_cells, int next_item_number);
    int get_next_stock_item_number() const;
    void set_next_stock_item_number(int number);

    // Размещают позицию без проверки срока годности: снимок должен
    // восстанавливаться ровно в том виде, в котором был сохранён.
    void restore_stock_item(const std::shared_ptr<Product>& product, int quantity, int item_number);
    void restore_order_item(const std::shared_ptr<OrderItem>& item);

    // Единое строковое представление склада для журнала:
    // склад "Главный склад" [3/100 ячеек]
    friend std::ostream& operator<<(std::ostream& os, const Warehouse& warehouse);
};

std::ostream& operator<<(std::ostream& os, const Warehouse& warehouse);