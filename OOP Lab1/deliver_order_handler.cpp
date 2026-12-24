#include "deliver_order_handler.h"
#include "deliver_order_command.h"
#include "shop_facade.h"
#include <memory>

std::optional<OperationResult> DeliverOrderHandler::handle(const std::vector<std::string>& tokens) {
    if (!starts_with(tokens, "deliver", "order")) return pass_to_next(tokens);
    if (tokens.size() != 3) return usage_error("deliver order <id>");
    auto order_id = parse_int(tokens[2]);
    if (!order_id.has_value()) return argument_error("ID заказа должен быть целым числом");
    return facade_.execute_command(std::make_unique<DeliverOrderCommand>(facade_, *order_id));
}
