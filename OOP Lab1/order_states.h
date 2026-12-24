#pragma once
#include "order_state.h"

// Конкретные состояния заказа. Группа состояний вынесена в один модуль:
// они образуют единое семейство алгоритмов State и не используются поодиночке.
class CreatedState : public OrderState {
public:
    void enter(Order& order) override;
    void exit(Order& order) override;
    OperationResult handleAction(Order& order, const std::string& action) override;
    std::string getName() const override { return "Created"; }
};

class PaidState : public OrderState {
public:
    void enter(Order& order) override;
    void exit(Order& order) override;
    OperationResult handleAction(Order& order, const std::string& action) override;
    std::string getName() const override { return "Paid"; }
};

class PackedState : public OrderState {
public:
    void enter(Order& order) override;
    void exit(Order& order) override;
    OperationResult handleAction(Order& order, const std::string& action) override;
    std::string getName() const override { return "Packed"; }
};

class ShippedState : public OrderState {
public:
    void enter(Order& order) override;
    void exit(Order& order) override;
    OperationResult handleAction(Order& order, const std::string& action) override;
    std::string getName() const override { return "Shipped"; }
};

class DeliveredState : public OrderState {
public:
    void enter(Order& order) override;
    void exit(Order& order) override;
    OperationResult handleAction(Order& order, const std::string& action) override;
    std::string getName() const override { return "Delivered"; }
};

class CancelledState : public OrderState {
public:
    void enter(Order& order) override;
    void exit(Order& order) override;
    OperationResult handleAction(Order& order, const std::string& action) override;
    std::string getName() const override { return "Cancelled"; }
};
