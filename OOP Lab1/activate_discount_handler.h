#pragma once
#include "handler.h"

class ActivateDiscountHandler : public Handler {
public:
    explicit ActivateDiscountHandler(ShopFacade& facade) : Handler(facade) {}

    std::optional<OperationResult> handle(const std::vector<std::string>& tokens) override;
};
