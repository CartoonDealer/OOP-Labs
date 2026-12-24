#include "deliver_order_command.h"
#include "shop_facade.h"

DeliverOrderCommand::DeliverOrderCommand(ShopFacade& facade, int order_id)
    : Command(facade), order_id_(order_id) {
}

OperationResult DeliverOrderCommand::do_execute() {
    return facade_.deliver_order(order_id_);
}
