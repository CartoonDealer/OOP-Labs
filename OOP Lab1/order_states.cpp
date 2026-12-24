#include "order_states.h"
#include "order.h"

namespace {

OperationResult invalid_action(const std::string& state, const std::string& action) {
    return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE,
        "Действие '" + action + "' недопустимо в состоянии " + state);
}

} // namespace

void CreatedState::enter(Order& order) {
    order.set_status(OrderStatus::PENDING);
    order.set_payment_status(PaymentStatus::UNPAID);
}

void CreatedState::exit(Order&) {
}

OperationResult CreatedState::handleAction(Order& order, const std::string& action) {
    if (action == "pay") {
        order.setState(std::make_unique<PaidState>());
        return OperationResult::success("Заказ переведён в состояние Paid");
    }
    if (action == "cancel") {
        order.setState(std::make_unique<CancelledState>());
        return OperationResult::success("Заказ переведён в состояние Cancelled");
    }
    return invalid_action(getName(), action);
}

void PaidState::enter(Order& order) {
    order.set_status(OrderStatus::PENDING);
    order.set_payment_status(PaymentStatus::PAID);
}

void PaidState::exit(Order&) {
}

OperationResult PaidState::handleAction(Order& order, const std::string& action) {
    if (action == "pack") {
        order.setState(std::make_unique<PackedState>());
        return OperationResult::success("Заказ переведён в состояние Packed");
    }
    if (action == "cancel") {
        order.setState(std::make_unique<CancelledState>());
        return OperationResult::success("Заказ переведён в состояние Cancelled");
    }
    return invalid_action(getName(), action);
}

void PackedState::enter(Order& order) {
    order.set_payment_status(PaymentStatus::PAID);
    order.set_status(OrderStatus::PACKED);
}

void PackedState::exit(Order&) {
}

OperationResult PackedState::handleAction(Order& order, const std::string& action) {
    if (action == "ship") {
        if (!order.has_delivery()) {
            return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE,
                "Нельзя отправить заказ без настроенной доставки");
        }
        order.setState(std::make_unique<ShippedState>());
        return OperationResult::success("Заказ переведён в состояние Shipped");
    }
    if (action == "cancel") {
        order.setState(std::make_unique<CancelledState>());
        return OperationResult::success("Заказ переведён в состояние Cancelled");
    }
    return invalid_action(getName(), action);
}

void ShippedState::enter(Order& order) {
    order.set_payment_status(PaymentStatus::PAID);
    order.set_status(OrderStatus::SHIPPED);
}

void ShippedState::exit(Order&) {
}

OperationResult ShippedState::handleAction(Order& order, const std::string& action) {
    if (action == "deliver") {
        order.setState(std::make_unique<DeliveredState>());
        return OperationResult::success("Заказ переведён в состояние Delivered");
    }
    return invalid_action(getName(), action);
}

void DeliveredState::enter(Order& order) {
    order.set_status(OrderStatus::DELIVERED);
}

void DeliveredState::exit(Order&) {
}

OperationResult DeliveredState::handleAction(Order&, const std::string& action) {
    return invalid_action(getName(), action);
}

void CancelledState::enter(Order& order) {
    // Финансовый и складской возврат выполняет ShopMediator::cancel_order()
    // ровно один раз до/вместе с этим переходом. Состояние терминально:
    // повторный cancel сюда не попадёт и не вернёт резерв второй раз.
    if (order.get_payment_status() == PaymentStatus::PAID) {
        order.set_payment_status(PaymentStatus::REFUNDED);
    }
    order.set_status(OrderStatus::CANCELLED);
}

void CancelledState::exit(Order&) {
}

OperationResult CancelledState::handleAction(Order&, const std::string& action) {
    return OperationResult::failure(OperationStatus::FAILED_BLOCKED,
        "Заказ отменён; действие '" + action + "' недопустимо");
}
