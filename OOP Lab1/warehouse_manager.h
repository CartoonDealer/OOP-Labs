#pragma once
#include <memory>
#include <string>
#include <vector>
#include "i_logger.h"
#include "product_factory.h"
#include "shop_memento.h"
#include "types.h"
#include "warehouse.h"

// Управление товарами поверх физических складов (Warehouse с ячейками из лаб. 1-2).
// Склады нумеруются с 1: номер склада и есть warehouse_id из команды "move product <id> to <warehouse_id>".
// Новые товары создаёт ProductFactory и размещает на складе №1. Id товара - целое число (в Product лежит строкой).
class WarehouseManager {
private:
    std::vector<std::shared_ptr<Warehouse>> warehouses_;
    ProductFactory factory_;
    int next_product_id_;
    std::shared_ptr<logging::ILogger> logger_;

    std::shared_ptr<Warehouse> get_warehouse(int warehouse_id) const;
    void log_event(logging::LogLevel level, const std::string& source, const std::string& message) const;

public:
    explicit WarehouseManager(const std::vector<std::shared_ptr<Warehouse>>& warehouses,
        std::shared_ptr<logging::ILogger> logger = nullptr);

    void set_logger(std::shared_ptr<logging::ILogger> logger);

    OperationResult add_product(const std::string& type, const std::string& name, int price, int quantity);
    OperationResult restore_product(const std::shared_ptr<Product>& snapshot, int warehouse_id); // для undo удаления
    OperationResult remove_product(int product_id);
    OperationResult change_price(int product_id, int new_price);
    OperationResult change_quantity(int product_id, int delta);
    OperationResult move_product(int product_id, int new_warehouse_id);
    OperationResult list_products() const;

    std::shared_ptr<Product> find_by_id(int product_id) const;            // живой объект склада
    std::shared_ptr<Product> get_product_snapshot(int product_id) const;  // независимая копия (clone)
    int get_stock_quantity(int product_id) const;                         // -1, если товара нет
    int find_warehouse_id(int product_id) const;                          // 0, если товара нет

    OperationResult place_order_item(const std::shared_ptr<OrderItem>& item);
    OperationResult remove_order_items(const std::string& order_id);

    int get_warehouse_count() const;

    // ---- Снимок/восстановление (лаб. 5) ----
    std::vector<WarehouseData> snapshot_warehouses() const;
    std::vector<WarehouseStockData> snapshot_stock();
    int get_next_product_id() const;
    const std::vector<std::shared_ptr<Warehouse>>& get_warehouses() const;

    // Атомарная замена набора складов (готовится заранее, затем перемещается).
    void replace_state(std::vector<std::shared_ptr<Warehouse>> warehouses, int next_product_id);
};
