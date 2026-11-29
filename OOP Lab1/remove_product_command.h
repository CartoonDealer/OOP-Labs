#pragma once
#include "command.h"
#include <memory>
#include "product.h"
#include <optional>

class RemoveProductCommand : public Command {
private:
    int product_id_;
    std::shared_ptr<Product> snapshot_;
    int warehouse_id_;

protected:
    OperationResult do_execute() override;
    OperationResult do_undo() override;

public:
    explicit RemoveProductCommand(ShopFacade& facade, int product_id);

    bool is_undoable() const override { return true; }
};
