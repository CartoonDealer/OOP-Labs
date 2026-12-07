#pragma once
#include "handler.h"

class LoadShopHandler : public Handler {
public:
    explicit LoadShopHandler(ShopFacade& facade) : Handler(facade) {}

    std::optional<OperationResult> handle(const std::vector<std::string>& tokens) override;
};
