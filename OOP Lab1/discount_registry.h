#pragma once
#include <string>
#include <vector>
#include "shop_memento.h"

class Order;

// Активные акции магазина (лаб. 5). Скидки хранятся как данные,
// чтобы их можно было сериализовать, и применяются к новому заказу.
class DiscountRegistry {
private:
    std::vector<DiscountData> discounts_;

public:
    DiscountRegistry() = default;

    void clear();
    void activate(const DiscountData& data);
    void restore(const std::vector<DiscountData>& discounts);

    const std::vector<DiscountData>& all() const;
    std::vector<DiscountData> active() const;

    // Применяет все действующие скидки к заказу.
    void apply_to(Order& order) const;

    std::string describe() const;

private:
    static void validate(const DiscountData& data);
};
