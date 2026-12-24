#include "cancel_order_command.h"
#include "shop_facade.h"

CancelOrderCommand::CancelOrderCommand(ShopFacade& facade, int order_id)
    : Command(facade), order_id_(order_id) {
}

OperationResult CancelOrderCommand::do_execute() {
    // Команда намеренно не undoable. Возврат денег/резерва выполняет
    // ShopMediator ровно один раз, а терминальное Cancelled и проверки
    // статуса в OrderManager/ShopMediator отклоняют повторную отмену.
    return facade_.cancel_order(order_id_);
}
