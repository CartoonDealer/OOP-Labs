#pragma once
#include "handler.h"

class SetFormatHandler : public Handler {
public:
    explicit SetFormatHandler(ShopFacade& facade) : Handler(facade) {}

    std::optional<OperationResult> handle(const std::vector<std::string>& tokens) override;
};
