#include "save_shop_command.h"
#include "shop_facade.h"

SaveShopCommand::SaveShopCommand(ShopFacade& facade, const std::string& filename)
    : Command(facade), filename_(filename) {
}

OperationResult SaveShopCommand::do_execute() {
    return facade_.save_shop(filename_);
}
