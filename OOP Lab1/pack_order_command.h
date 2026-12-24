#pragma once
#include "command.h"

class PackOrderCommand : public Command {
private:
    int order_id_;

protected:
    OperationResult do_execute() override;

public:
    explicit PackOrderCommand(ShopFacade& facade, int order_id);
};
