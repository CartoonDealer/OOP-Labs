#pragma once
#include "command.h"
#include <string>

// Загрузка полностью заменяет состояние, поэтому команда не хранится
// в истории (история очищается в ShopFacade::restore).
class LoadShopCommand : public Command {
private:
    std::string filename_;

protected:
    OperationResult do_execute() override;

public:
    LoadShopCommand(ShopFacade& facade, const std::string& filename);

    bool is_undoable() const override { return false; }
    bool should_be_stored_in_history() const override { return false; }
};
