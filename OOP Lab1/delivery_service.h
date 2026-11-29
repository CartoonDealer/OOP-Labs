#pragma once
#include <memory>
#include <string>
#include "delivery.h"
#include "order.h"
#include "types.h"

// Служба доставки. Поверх стратегий доставки из лаб. 2 (CourierDelivery, PickupDelivery, PostDelivery:
// правила региона/веса и стоимость) добавляет ограниченное число курьеров, пунктов выдачи и почтовых отделений.
// Стратегия кладётся в заказ напрямую (без DeliveryProxy: его кэш печатает сообщение при каждом пересчёте цены).
class DeliveryService {
private:
    int couriers_;
    int pickup_points_;
    int post_offices_;
    const int couriers_capacity_;
    const int pickup_points_capacity_;
    const int post_offices_capacity_;

    int* free_slots_for(DeliveryType type);
    int capacity_for(DeliveryType type) const;
    static std::shared_ptr<Delivery> make_strategy(DeliveryType type);

public:
    DeliveryService(int couriers = 3, int pickup_points = 5, int post_offices = 10);

    bool is_available(DeliveryType type, const Order& order) const;
    std::string get_unavailability_reason(DeliveryType type, const Order& order) const;
    double calculate_cost(DeliveryType type, const Order& order) const;

    // Занимает слот и записывает доставку в заказ
    OperationResult schedule_delivery(Order& order, DeliveryType type);
    // Освобождает слот. Предусловие (есть занятые слоты) проверяется до изменения
    OperationResult release_delivery(DeliveryType type);
};
