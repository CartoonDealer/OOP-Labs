#pragma once
#include "command.h"
#include <string>

// Сохранение снимка не меняет состояние магазина, поэтому команда
// не попадает в историю undo.
class SaveShopCommand : public Command {
private:
    std::string filename_;

protected:
    OperationResult do_execute() override;

public:
    SaveShopCommand(ShopFacade& facade, const std::string& filename);

    bool is_undoable() const override { return false; }
    bool should_be_stored_in_history() const override { return false; }
};
