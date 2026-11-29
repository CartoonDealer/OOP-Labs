#include "set_format_handler.h"
#include "shop_facade.h"

std::optional<OperationResult> SetFormatHandler::handle(const std::vector<std::string>& tokens) {
    if (!starts_with(tokens, "set_format")) return pass_to_next(tokens);
    if (tokens.size() != 2) return usage_error("set_format <text|json|csv>");
    return facade_.set_format(tokens[1]);
}
