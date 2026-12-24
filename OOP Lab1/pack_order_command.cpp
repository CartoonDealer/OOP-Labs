#include "pack_order_command.h"
#include "shop_facade.h"

PackOrderCommand::PackOrderCommand(ShopFacade& facade, int order_id)
    : Command(facade), order_id_(order_id) {
}

OperationResult PackOrderCommand::do_execute() {
    return facade_.pack_order(order_id_);
}
