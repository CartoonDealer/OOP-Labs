#pragma once
#include "discount.h"

class FreeDeliveryDiscount : public Discount {
public:
    void apply(Order& order) const override;
};