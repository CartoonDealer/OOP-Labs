#pragma once
#include "command.h"

// do_undo() намеренно не переопределяется: отмена заказа необратима и
// выполняется ровно один раз; повторный вызов отклоняется состоянием Cancelled.
class CancelOrderCommand : public Command {
private:
    int order_id_;

protected:
    OperationResult do_execute() override;

public:
    explicit CancelOrderCommand(ShopFacade& facade, int order_id);
};
