#include "pack_order_handler.h"
#include "pack_order_command.h"
#include "shop_facade.h"
#include <memory>

std::optional<OperationResult> PackOrderHandler::handle(const std::vector<std::string>& tokens) {
    if (!starts_with(tokens, "pack", "order")) return pass_to_next(tokens);
    if (tokens.size() != 3) return usage_error("pack order <id>");
    auto order_id = parse_int(tokens[2]);
    if (!order_id.has_value()) return argument_error("ID заказа должен быть целым числом");
    return facade_.execute_command(std::make_unique<PackOrderCommand>(facade_, *order_id));
}
