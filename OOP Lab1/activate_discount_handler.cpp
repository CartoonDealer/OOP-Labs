#include "activate_discount_handler.h"
#include "shop_facade.h"

std::optional<OperationResult> ActivateDiscountHandler::handle(const std::vector<std::string>& tokens) {
    if (!starts_with(tokens, "activate", "discount")) return pass_to_next(tokens);
    if (tokens.size() < 3) {
        return usage_error("activate discount <percent|cashback|free_delivery> <значение>");
    }

    const std::string& type = tokens[2];
    int value = 0;
    if (type == "free_delivery") {
        if (tokens.size() == 4) {
            auto parsed = parse_int(tokens[3]);
            if (!parsed.has_value()) return argument_error("Значение скидки должно быть целым числом");
            value = *parsed;
        }
        else if (tokens.size() != 3) {
            return usage_error("activate discount free_delivery");
        }
    }
    else {
        if (tokens.size() != 4) {
            return usage_error("activate discount <percent|cashback> <значение>");
        }
        auto parsed = parse_int(tokens[3]);
        if (!parsed.has_value()) return argument_error("Значение скидки должно быть целым числом");
        value = *parsed;
    }
    return facade_.activate_discount(type, value);
}
