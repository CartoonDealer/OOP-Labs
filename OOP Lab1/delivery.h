#pragma once
#include <string>
#include <memory>

class Order;

enum class DeliveryType {
    COURIER,
    POST,
    PICKUP
};

inline std::string delivery_type_to_string(DeliveryType type) {
    switch (type) {
    case DeliveryType::COURIER: return "courier";
    case DeliveryType::PICKUP: return "pickup";
    case DeliveryType::POST: return "post";
    default: return "unknown";
    }
}

// true и результат в out, если строка - известный тип доставки (courier / pickup / post)
inline bool delivery_type_from_string(const std::string& text, DeliveryType& out) {
    if (text == "courier") { out = DeliveryType::COURIER; return true; }
    if (text == "pickup") { out = DeliveryType::PICKUP; return true; }
    if (text == "post") { out = DeliveryType::POST; return true; }
    return false;
}

class Delivery {
public:
    virtual ~Delivery() = default;

    virtual double get_cost(const Order& order) const = 0;
    virtual std::string get_estimated_time() const = 0;
    virtual bool is_available(const Order& order) const = 0;

    virtual std::string get_unavailability_reason(const Order& order) const = 0;

    virtual std::shared_ptr<Delivery> clone() const = 0;
    virtual DeliveryType get_type() const = 0;
};

Order& operator<<(const Delivery& delivery, Order& order);