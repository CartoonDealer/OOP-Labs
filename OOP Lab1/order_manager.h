#pragma once
#include <vector>
#include <memory>
#include <string>
#include <map>
#include <set>
#include "i_logger.h"
#include "order.h"
#include "customer.h"
#include "order_item.h"
#include "i_observer.h"
#include "shop_memento.h"
#include "warehouse.h"
#include "types.h"

class OrderManager : public IObserver {
private:
    std::vector<std::shared_ptr<Order>> orders;
    std::set<std::string> unique_customers;
    double turnover;

    int max_active_orders;
    int next_order_id;

    std::vector<std::shared_ptr<Warehouse>> main_warehouses;
    std::vector<std::shared_ptr<Warehouse>> pvz_warehouses;
    std::shared_ptr<logging::ILogger> logger_;

    void sync_inventory(const std::shared_ptr<Order>& order);
    static bool is_open_status(OrderStatus status); // заказ ещё в работе (не выдан, не доставлен, не отменён)
    void log_event(logging::LogLevel level, const std::string& source, const std::string& message) const;

public:
    explicit OrderManager(int max_orders = 15, std::shared_ptr<logging::ILogger> logger = nullptr);

    ~OrderManager();

    void set_logger(std::shared_ptr<logging::ILogger> logger);

    void set_warehouses(std::vector<std::shared_ptr<Warehouse>> main_whs,
        std::vector<std::shared_ptr<Warehouse>> pvz_whs);

    // Проверка лимитов заказа БЕЗ побочных эффектов (используется и самим create_order, и посредником заранее)
    OperationResult validate_new_order(const std::shared_ptr<Customer>& customer,
        const std::vector<std::shared_ptr<OrderItem>>& items) const;
    std::shared_ptr<Order> create_order(std::shared_ptr<Customer> customer,
        const std::vector<std::shared_ptr<OrderItem>>& items);

    void on_order_event(const OrderEvent& event) override;

    double get_turnover() const;
    int get_customer_count() const;
    int get_active_orders_count() const;
    int get_completed_orders_count() const;
    int get_cancelled_orders_count() const;
    int get_pvz_orders_count() const;
    void print_stats() const;

    const std::vector<std::shared_ptr<Order>>& get_orders() const;

    // ---- Жизненный цикл заказа для лаб. 3 (номер заказа = число после "ORD-") ----
    // Менеджер только следит за допустимыми переходами статусов. Деньги, остатки и доставка - дело посредника.
    std::shared_ptr<Order> find_order(int number) const;
    OperationResult confirm_payment(int number);   // Created -> Paid
    OperationResult pack_order(int number);        // Paid -> Packed
    OperationResult ship_order(int number);        // Packed (или legacy PENDING+PAID) -> Shipped
    OperationResult deliver_order(int number);     // Shipped -> Delivered
    OperationResult cancel_order(int number);      // Created/Paid/Packed -> Cancelled
    OperationResult rollback_order(const std::string& order_id); // откат только что созданного заказа (компенсация)

    bool has_active_order_with_product(const std::string& product_id) const; // товар зарезервирован заказом в сборке
    int get_reserved_units_count() const;
    std::string get_orders_report() const;
    std::string get_statistics_report() const;

    // ---- Снимок/восстановление (лаб. 5) ----
    std::vector<OrderData> snapshot_orders() const;
    int get_next_order_id() const;
    int get_max_active_orders() const;
    void set_max_active_orders(int max_orders);

    // Заказы должны быть уже подписаны на этот менеджер (см. ShopFacade::restore):
    // это позволяет выполнить замену состояния без исключений.
    void replace_orders(std::vector<std::shared_ptr<Order>> new_orders,
        std::set<std::string> new_unique_customers,
        int new_next_order_id, double new_turnover, int new_max_active_orders);
};