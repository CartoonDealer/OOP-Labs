#include "free_delivery_discount.h"
#include "order.h"

void FreeDeliveryDiscount::apply(Order& order) const {
    order.set_free_delivery(true);
}