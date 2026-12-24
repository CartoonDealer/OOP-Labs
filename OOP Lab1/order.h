#pragma once
#include <string>
#include <vector>
#include <memory>
#include <iostream>
#include "order_item.h"
#include "customer.h"
#include "order_status.h"
#include "order_state.h"
#include "i_observable.h"
#include "delivery.h"
#include "discount.h"

class Order : public IObservable {
private:
    std::string id;
    std::shared_ptr<Customer> customer;
    std::vector<std::shared_ptr<OrderItem>> items;
    OrderStatus status;
    PaymentStatus payment_status;
    std::shared_ptr<Delivery> delivery;
    bool is_free_delivery;
    bool is_notifying;
    double discount_amount;
    std::string created_at;
    std::vector<std::string> applied_discounts;

    int pending_cashback; 

    // ---- Паттерн «Состояние» (лаб. 6) ----
    std::unique_ptr<OrderState> state_;
    std::unique_ptr<OrderState> pending_state_;
    bool in_state_action_;

public:
    Order(const std::string& id, std::shared_ptr<Customer> customer);

    std::string get_id() const;
    std::shared_ptr<Customer> get_customer() const;
    const std::vector<std::shared_ptr<OrderItem>>& get_items() const;
    OrderStatus get_status() const;
    PaymentStatus get_payment_status() const;
    DeliveryType get_delivery_type() const;
    bool has_delivery() const { return delivery != nullptr; }
    bool is_free_delivery_enabled() const;
    std::string get_created_at() const;
    const std::vector<std::string>& get_applied_discounts() const;

    void add_item(std::shared_ptr<OrderItem> item);
    void set_status(OrderStatus new_status);
    void set_payment_status(PaymentStatus new_status);
    void set_delivery(std::shared_ptr<Delivery> new_delivery);
    void set_free_delivery(bool free);
    void set_created_at(const std::string& created_at);
    void add_applied_discount(const std::string& name);

    // State pattern: заказ делегирует допустимость и смену состояния объекту OrderState.
    void setState(std::unique_ptr<OrderState> new_state);
    OperationResult handleAction(const std::string& action);
    std::string get_state_name() const;
    const OrderState* get_state() const { return state_.get(); }

    // Синхронизирует state_ с полями status/payment (для legacy-методов и restore).
    void synchronize_state();

    double get_items_total() const;
    double get_total_price() const;
    double get_total_weight() const;
    int get_total_quantity() const;

    void add_discount_amount(double amount);
    void set_discount_amount(double amount);
    double get_discount_amount() const;

    void set_pending_cashback(int points);
    int get_pending_cashback() const;

    Order& operator+(const Discount& discount);

    // Подробное многострочное представление для меню (как раньше).
    void print_detailed(std::ostream& os) const;

    // Краткое однострочное представление для журнала:
    // order #ORD-1 [PENDING (Сборка)/ОЖИДАЕТ ОПЛАТЫ] client=... items=... total=... руб.
    friend std::ostream& operator<<(std::ostream& os, const Order& order);
};