#pragma once
#include "handler.h"

class DeliverOrderHandler : public Handler {
public:
    explicit DeliverOrderHandler(ShopFacade& facade) : Handler(facade) {}

    std::optional<OperationResult> handle(const std::vector<std::string>& tokens) override;
};
