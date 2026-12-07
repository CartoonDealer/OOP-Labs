#include "save_shop_handler.h"
#include "save_shop_command.h"
#include "shop_facade.h"
#include <memory>

std::optional<OperationResult> SaveShopHandler::handle(const std::vector<std::string>& tokens) {
    if (!starts_with(tokens, "save")) return pass_to_next(tokens);
    if (tokens.size() != 2) return usage_error("save <имя файла>");
    return facade_.execute_command(std::make_unique<SaveShopCommand>(facade_, tokens[1]));
}
