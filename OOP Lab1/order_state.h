#pragma once
#include <string>
#include "types.h"

class Order;

// Базовый класс состояния заказа (паттерн «Состояние», лаб. 6).
// Каждый конкретный статус сам решает, какие действия допустимы и в какое
// состояние они переводят заказ.
class OrderState {
protected:
    Order* context_ = nullptr;

public:
    virtual ~OrderState() = default;

    virtual void enter(Order& order) = 0;
    virtual void exit(Order& order) = 0;
    virtual OperationResult handleAction(Order& order, const std::string& action) = 0;
    virtual std::string getName() const = 0;

    // Синоним handleAction из формулировки задания.
    OperationResult handle(Order& order, const std::string& action) {
        return handleAction(order, action);
    }

    Order* getContext() const { return context_; }
    void bind(Order* order) { context_ = order; }
};
