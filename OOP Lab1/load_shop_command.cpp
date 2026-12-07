#include "load_shop_command.h"
#include "shop_facade.h"

LoadShopCommand::LoadShopCommand(ShopFacade& facade, const std::string& filename)
    : Command(facade), filename_(filename) {
}

OperationResult LoadShopCommand::do_execute() {
    return facade_.load_shop(filename_);
}
