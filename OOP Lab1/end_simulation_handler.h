#pragma once
#include "handler.h"

class EndSimulationHandler : public Handler {
public:
    explicit EndSimulationHandler(ShopFacade& facade) : Handler(facade) {}

    std::optional<OperationResult> handle(const std::vector<std::string>& tokens) override;
};
