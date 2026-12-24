#pragma once
#include "handler.h"

class StartSimulationHandler : public Handler {
public:
    explicit StartSimulationHandler(ShopFacade& facade) : Handler(facade) {}

    std::optional<OperationResult> handle(const std::vector<std::string>& tokens) override;
};
