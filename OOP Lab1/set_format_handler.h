#pragma once
#include "handler.h"

// Команда set_format <text|json|csv>: переключает адаптер формата в рантайме.
class SetFormatHandler : public Handler {
public:
    explicit SetFormatHandler(ShopFacade& facade) : Handler(facade) {}

    std::optional<OperationResult> handle(const std::vector<std::string>& tokens) override;
};
