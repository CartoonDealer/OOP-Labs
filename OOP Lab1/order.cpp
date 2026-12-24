#include "order.h"
#include "order_states.h"
#include <ctime>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace {

std::string current_timestamp() {
    std::time_t now = std::time(nullptr);
    std::tm local_tm{};
#ifdef _WIN32
    localtime_s(&local_tm, &now);
#else
    localtime_r(&now, &local_tm);
#endif
    char buffer[32] = {};
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &local_tm);
    return buffer;
}

} // namespace

Order::Order(const std::string& id, std::shared_ptr<Customer> customer)
    : id(id), customer(customer), status(OrderStatus::PENDING),
    payment_status(PaymentStatus::UNPAID), is_free_delivery(false), is_notifying(false),
    discount_amount(0.0), created_at(current_timestamp()), pending_cashback(0),
    state_(std::make_unique<CreatedState>()), in_state_action_(false) {
    state_->bind(this);
    state_->enter(*this);
} 

void Order::setState(std::unique_ptr<OrderState> new_state) {
    if (!new_state) return;
    if (in_state_action_) {
        pending_state_ = std::move(new_state);
        return;
    }
    if (state_) state_->exit(*this);
    state_ = std::move(new_state);
    state_->bind(this);
    state_->enter(*this);
}

OperationResult Order::handleAction(const std::string& action) {
    synchronize_state();
    if (!state_) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE,
            "У заказа не задано состояние");
    }

    in_state_action_ = true;
    OperationResult result = state_->handleAction(*this, action);
    in_state_action_ = false;

    if (result.is_success() && pending_state_) {
        std::unique_ptr<OrderState> next = std::move(pending_state_);
        if (state_) state_->exit(*this);
        state_ = std::move(next);
        state_->bind(this);
        state_->enter(*this);
    }
    else if (!result.is_success()) {
        pending_state_.reset();
    }
    return result;
}

std::string Order::get_state_name() const {
    return state_ ? state_->getName() : "None";
}

void Order::synchronize_state() {
    std::unique_ptr<OrderState> desired;
    switch (status) {
    case OrderStatus::CANCELLED:
        desired = std::make_unique<CancelledState>();
        break;
    case OrderStatus::PACKED:
        desired = std::make_unique<PackedState>();
        break;
    case OrderStatus::SHIPPED:
    case OrderStatus::AT_PICKUP_POINT:
    case OrderStatus::AT_POST_OFFICE:
    case OrderStatus::RETURNING:
        desired = std::make_unique<ShippedState>();
        break;
    case OrderStatus::DELIVERED:
    case OrderStatus::ISSUED:
        desired = std::make_unique<DeliveredState>();
        break;
    case OrderStatus::PENDING:
        desired = (payment_status == PaymentStatus::PAID)
            ? std::unique_ptr<OrderState>(std::make_unique<PaidState>())
            : std::unique_ptr<OrderState>(std::make_unique<CreatedState>());
        break;
    }
    if (!desired) return;
    if (state_ && state_->getName() == desired->getName()) return;
    state_ = std::move(desired);
    state_->bind(this);
}

std::string Order::get_id() const { return id; }
std::shared_ptr<Customer> Order::get_customer() const { return customer; }
const std::vector<std::shared_ptr<OrderItem>>& Order::get_items() const { return items; }
OrderStatus Order::get_status() const { return status; }
PaymentStatus Order::get_payment_status() const { return payment_status; }
bool Order::is_free_delivery_enabled() const { return is_free_delivery; }
std::string Order::get_created_at() const { return created_at; }
const std::vector<std::string>& Order::get_applied_discounts() const { return applied_discounts; }

void Order::set_created_at(const std::string& new_created_at) {
    created_at = new_created_at;
}

void Order::add_applied_discount(const std::string& name) {
    applied_discounts.push_back(name);
}

void Order::set_discount_amount(double amount) {
    if (amount < 0.0) throw std::invalid_argument("Скидка не может быть отрицательной");
    discount_amount = amount;
}

DeliveryType Order::get_delivery_type() const {
    if (delivery == nullptr) return DeliveryType::PICKUP;
    return delivery->get_type();
}

void Order::add_item(std::shared_ptr<OrderItem> item) {
    items.push_back(item);
}

void Order::set_status(OrderStatus new_status) {
    if (status == new_status) return;

    if (is_notifying) {
        std::cout << "[!] Попытка изменить статус заказа " << id
            << " во время рассылки событий предотвращена!\n";
        return;
    }

    is_notifying = true;
    OrderStatus old = status;
    status = new_status;

    OrderEvent event(id, old, status, payment_status, payment_status);
    notify(event);

    is_notifying = false;
}

void Order::set_payment_status(PaymentStatus new_status) {
    if (payment_status == new_status) return;

    if (is_notifying) {
        std::cout << "[!] Попытка изменить статус оплаты заказа " << id
            << " во время рассылки событий предотвращена!\n";
        return;
    }

    is_notifying = true;
    PaymentStatus old = payment_status;
    payment_status = new_status;

    OrderEvent event(id, status, status, old, payment_status);
    notify(event);

    is_notifying = false;
}

void Order::set_delivery(std::shared_ptr<Delivery> new_delivery) {
    delivery = new_delivery;
}

void Order::set_free_delivery(bool free) {
    is_free_delivery = free;
}

void Order::add_discount_amount(double amount) {
    if (amount > 0) discount_amount += amount;
}

double Order::get_discount_amount() const { return discount_amount; }

void Order::set_pending_cashback(int points) { pending_cashback = points; }
int Order::get_pending_cashback() const { return pending_cashback; }

double Order::get_items_total() const {
    double items_total = 0.0;
    for (const auto& item : items) {
        items_total += item->get_product()->get_price().get_value() * item->get_quantity();
    }
    return items_total;
}

double Order::get_total_price() const {
    double final_items_total = get_items_total() - discount_amount;
    if (final_items_total < 0) final_items_total = 0;

    double delivery_cost = 0.0;
    if (delivery != nullptr && !is_free_delivery) {
        delivery_cost = delivery->get_cost(*this);
    }
    return final_items_total + delivery_cost;
}

double Order::get_total_weight() const {
    double total = 0.0;
    for (const auto& item : items) {
        total += item->get_product()->get_weight().get_value() * item->get_quantity();
    }
    return total;
}

int Order::get_total_quantity() const {
    int total = 0;
    for (const auto& item : items) {
        total += item->get_quantity();
    }
    return total;
}

Order& Order::operator+(const Discount& discount) {
    discount.apply(*this);
    return *this;
}

std::ostream& operator<<(std::ostream& os, const Order& order) {
    os << "order #" << order.id
        << " [" << order_status_code(order.status) << "/" << payment_status_code(order.payment_status) << "]"
        << " client=" << (order.customer ? order.customer->get_full_name() : std::string("нет"))
        << " items=" << order.get_total_quantity()
        << " total=" << std::fixed << std::setprecision(0) << order.get_total_price() << " руб."
        << " delivery=" << delivery_type_to_string(order.get_delivery_type());
    return os;
}

void Order::print_detailed(std::ostream& os) const {
    os << "=== Заказ #" << id << " ===\n";
    os << "Клиент: " << customer->get_full_name() << "\n";
    os << "Статус доставки: " << status_to_string(status) << "\n";
    os << "Статус оплаты: " << payment_status_to_string(payment_status) << "\n";
    os << "Товары:\n";
    for (const auto& item : items) {
        os << "  - " << item->get_product()->get_name()
            << " x" << item->get_quantity()
            << " (Локация: " << item->get_location() << ")\n";
    }
    if (discount_amount > 0) os << "Скидка: -" << discount_amount << " руб.\n";
    os << "Итого к оплате: " << get_total_price() << " руб.\n";
}

Order& operator<<(const Delivery& delivery, Order& order) {
    order.set_delivery(delivery.clone());
    return order;
}