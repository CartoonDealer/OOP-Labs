#pragma once
#include "handler.h"

class SetLoggerHandler : public Handler {
public:
    explicit SetLoggerHandler(ShopFacade& facade) : Handler(facade) {}

    std::optional<OperationResult> handle(const std::vector<std::string>& tokens) override;
};
