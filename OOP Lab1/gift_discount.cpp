#include "gift_discount.h"
#include "order.h"

GiftDiscount::GiftDiscount(std::shared_ptr<OrderItem> gift) : gift_item(gift) {}

void GiftDiscount::apply(Order& order) const {
    for (const auto& item : order.get_items()) {
        if (item->get_product()->get_id() == gift_item->get_product()->get_id()) {
            return; 
        }
    }
    order.add_item(gift_item);
}