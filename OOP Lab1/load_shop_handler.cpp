#include "load_shop_handler.h"
#include "load_shop_command.h"
#include "shop_facade.h"
#include <memory>

std::optional<OperationResult> LoadShopHandler::handle(const std::vector<std::string>& tokens) {
    if (!starts_with(tokens, "load")) return pass_to_next(tokens);
    if (tokens.size() != 2) return usage_error("load <имя файла>");
    return facade_.execute_command(std::make_unique<LoadShopCommand>(facade_, tokens[1]));
}
