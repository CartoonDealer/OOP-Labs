#pragma once
#include "handler.h"

class NextTurnHandler : public Handler {
public:
    explicit NextTurnHandler(ShopFacade& facade) : Handler(facade) {}

    std::optional<OperationResult> handle(const std::vector<std::string>& tokens) override;
};
