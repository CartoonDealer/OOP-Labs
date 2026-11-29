#pragma once
#include "discount.h"
#include "order_item.h"
#include <memory>

class GiftDiscount : public Discount {
private:
    std::shared_ptr<OrderItem> gift_item; 
public:
    explicit GiftDiscount(std::shared_ptr<OrderItem> gift);
    void apply(Order& order) const override;
};