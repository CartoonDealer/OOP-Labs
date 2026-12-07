#include "delivery_service.h"
#include "courier_delivery.h"
#include "pickup_delivery.h"
#include "post_delivery.h"

DeliveryService::DeliveryService(int couriers, int pickup_points, int post_offices)
    : couriers_(couriers), pickup_points_(pickup_points), post_offices_(post_offices),
    couriers_capacity_(couriers), pickup_points_capacity_(pickup_points), post_offices_capacity_(post_offices) {
}

int* DeliveryService::free_slots_for(DeliveryType type) {
    switch (type) {
    case DeliveryType::COURIER: return &couriers_;
    case DeliveryType::PICKUP: return &pickup_points_;
    case DeliveryType::POST: return &post_offices_;
    }
    return nullptr;
}

int DeliveryService::capacity_for(DeliveryType type) const {
    switch (type) {
    case DeliveryType::COURIER: return couriers_capacity_;
    case DeliveryType::PICKUP: return pickup_points_capacity_;
    case DeliveryType::POST: return post_offices_capacity_;
    }
    return 0;
}

std::shared_ptr<Delivery> DeliveryService::make_strategy(DeliveryType type) {
    switch (type) {
    case DeliveryType::COURIER: return std::make_shared<CourierDelivery>();
    case DeliveryType::PICKUP: return std::make_shared<PickupDelivery>();
    case DeliveryType::POST: return std::make_shared<PostDelivery>();
    }
    return nullptr;
}

std::string DeliveryService::get_unavailability_reason(DeliveryType type, const Order& order) const {
    int* slots = const_cast<DeliveryService*>(this)->free_slots_for(type);
    if (!slots || *slots <= 0) return "Нет свободных мест для доставки '" + delivery_type_to_string(type) + "'";
    return make_strategy(type)->get_unavailability_reason(order);
}

bool DeliveryService::is_available(DeliveryType type, const Order& order) const {
    return get_unavailability_reason(type, order).empty();
}

double DeliveryService::calculate_cost(DeliveryType type, const Order& order) const {
    return make_strategy(type)->get_cost(order);
}

OperationResult DeliveryService::schedule_delivery(Order& order, DeliveryType type) {
    std::string reason = get_unavailability_reason(type, order);
    if (!reason.empty()) return OperationResult::failure(OperationStatus::FAILED_UNAVAILABLE, reason);

    auto strategy = make_strategy(type);
    --(*free_slots_for(type));
    order.set_delivery(strategy);
    return OperationResult::success("Доставка заказа " + order.get_id() + " запланирована (" +
        delivery_type_to_string(type) + ", срок: " + strategy->get_estimated_time() + ")");
}

OperationResult DeliveryService::release_delivery(DeliveryType type) {
    int* slots = free_slots_for(type);
    if (!slots || *slots >= capacity_for(type)) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE,
            "Нечего освобождать: все места доставки '" + delivery_type_to_string(type) + "' и так свободны");
    }
    ++(*slots);
    return OperationResult::success("Место доставки '" + delivery_type_to_string(type) + "' освобождено");
}

DeliveryStateData DeliveryService::snapshot_state() const {
    DeliveryStateData state;
    state.couriersFree = couriers_;
    state.pickupFree = pickup_points_;
    state.postFree = post_offices_;
    state.couriersCapacity = couriers_capacity_;
    state.pickupCapacity = pickup_points_capacity_;
    state.postCapacity = post_offices_capacity_;
    return state;
}

bool DeliveryService::validate_state(const DeliveryStateData& state) const {
    if (state.couriersCapacity != couriers_capacity_ ||
        state.pickupCapacity != pickup_points_capacity_ ||
        state.postCapacity != post_offices_capacity_) {
        return false;
    }
    if (state.couriersFree < 0 || state.couriersFree > couriers_capacity_) return false;
    if (state.pickupFree < 0 || state.pickupFree > pickup_points_capacity_) return false;
    if (state.postFree < 0 || state.postFree > post_offices_capacity_) return false;
    return true;
}

void DeliveryService::restore_state(const DeliveryStateData& state) {
    if (!validate_state(state)) {
        throw std::invalid_argument("Снимок: некорректное состояние службы доставки");
    }
    couriers_ = state.couriersFree;
    pickup_points_ = state.pickupFree;
    post_offices_ = state.postFree;
}
