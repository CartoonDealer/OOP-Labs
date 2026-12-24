#pragma once
#include "handler.h"

class PackOrderHandler : public Handler {
public:
    explicit PackOrderHandler(ShopFacade& facade) : Handler(facade) {}

    std::optional<OperationResult> handle(const std::vector<std::string>& tokens) override;
};
