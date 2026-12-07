#pragma once
#include "handler.h"

class SaveShopHandler : public Handler {
public:
    explicit SaveShopHandler(ShopFacade& facade) : Handler(facade) {}

    std::optional<OperationResult> handle(const std::vector<std::string>& tokens) override;
};
