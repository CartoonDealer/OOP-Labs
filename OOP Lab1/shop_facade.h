#pragma once
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "command.h"
#include "command_history.h"
#include "delivery.h"
#include "discount_registry.h"
#include "error_handler.h"
#include "handler.h"
#include "input_processor.h"
#include "log_proxy.h"
#include "shop_memento.h"
#include "shop_settings.h"
#include "types.h"
#include "order_item_request.h"
#include "product.h"
#include "shop_mediator.h"
#include "warehouse_manager.h"

// Фасад: единая точка входа. Бизнес-логики здесь нет — только делегирование:
// товары -> Warehouse (+ события в ShopMediator), заказы -> ShopMediator.
// Дополнительно фасад логирует действия пользователя (USER) и ошибки (ERROR).
class ShopFacade : public InputProcessor {
private:
    WarehouseManager& warehouse_manager_;
    ShopMediator& mediator_;
    std::shared_ptr<logging::ILogger> logger_;
    std::shared_ptr<logging::LoggingProxy> log_proxy_;
    ErrorHandler error_handler_;
    DiscountRegistry discounts_;
    ShopSettings settings_;
    CommandHistory history_;
    std::vector<std::unique_ptr<Handler>> handlers_;
    Handler* first_handler_;
    bool simulationFacade_;

    void build_chain();

public:
    // logger - прокси-логгер из лаб. 4. Второй и последующие вызовы без него
    // сохраняют старое поведение: журнал отключён (NullLogger).
    ShopFacade(WarehouseManager& warehouse_manager, ShopMediator& mediator,
        std::shared_ptr<logging::LoggingProxy> logger = nullptr,
        bool simulationFacade = false);
    ~ShopFacade() override;

    // Цепочка обработчиков хранит ссылки на *this, поэтому копирование
    // и перемещение фасада запрещены.
    ShopFacade(const ShopFacade&) = delete;
    ShopFacade& operator=(const ShopFacade&) = delete;
    ShopFacade(ShopFacade&&) = delete;
    ShopFacade& operator=(ShopFacade&&) = delete;

    // Ввод пользователя -> цепочка обязанностей -> команда -> execute_command
    OperationResult process_input(const std::string& input) override;

    // Управление подсистемой логирования через прокси (команды set_logger / set_format).
    OperationResult set_logger(const std::string& type, const std::string& file_path = "");
    OperationResult set_format(const std::string& type);

    // ---- Снимок и сохранение/загрузка (лаб. 5) ----
    // ShopFacade выполняет роль ShopSystem (Originator) из задания.
    ShopMemento createMemento();
    void restore(const ShopMemento& memento);
    OperationResult save_shop(const std::string& filename);
    OperationResult load_shop(const std::string& filename);

    // Акции/скидки (используются сценарием сохранения).
    OperationResult activate_discount(const std::string& type, int value);
    std::string discounts_description() const;
    std::string settings_description() const;

    // Паттерн "Команда": выполнить и положить в историю
    OperationResult execute_command(std::unique_ptr<Command> command);
    OperationResult undo_last();
    size_t get_history_size() const;

    // Товары
    OperationResult add_product(const std::string& type, const std::string& name, int price, int quantity);
    OperationResult change_price(int id, int new_price);
    OperationResult change_quantity(int id, int delta);
    OperationResult move_product(int id, int new_warehouse_id);
    OperationResult remove_product(int id);
    OperationResult list_products();
    std::shared_ptr<Product> get_product_snapshot(int id) const; // независимая копия для undo
    int get_product_warehouse(int id) const;                    // номер склада, 0 - товара нет
    OperationResult restore_product(const std::shared_ptr<Product>& snapshot, int warehouse_id);

    // Заказы
    OperationResult create_order(const std::string& customer, const std::vector<OrderItemRequest>& items, DeliveryType delivery_type);
    OperationResult cancel_order(int order_id);
    OperationResult confirm_payment(int order_id);
    OperationResult pack_order(int order_id);
    OperationResult ship_order(int order_id);
    OperationResult deliver_order(int order_id);
    OperationResult list_orders();
    OperationResult get_statistics();

    // Данные для симуляции (лаб. 6).
    std::shared_ptr<Order> find_order(int order_id) const;
    int get_completed_orders_count() const;
    int get_total_orders_count() const;
    double get_turnover() const;
    bool has_available_stock() const;
    std::vector<int> get_available_product_ids() const;
    int get_stock_quantity(int product_id) const;
};
