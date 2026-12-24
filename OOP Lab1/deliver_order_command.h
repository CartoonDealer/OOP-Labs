#pragma once
#include "command.h"

class DeliverOrderCommand : public Command {
private:
    int order_id_;

protected:
    OperationResult do_execute() override;

public:
    explicit DeliverOrderCommand(ShopFacade& facade, int order_id);
};
