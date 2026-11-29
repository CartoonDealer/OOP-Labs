#include "cashback_discount.h"
#include "order.h"

CashbackDiscount::CashbackDiscount(int percent) : percent(percent) {}

void CashbackDiscount::apply(Order& order) const {

    double items_total = order.get_items_total() - order.get_discount_amount();
    if (items_total < 0) items_total = 0;

    int points = static_cast<int>(items_total * (percent / 100.0));

    order.set_pending_cashback(order.get_pending_cashback() + points);
}