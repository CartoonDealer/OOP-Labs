#pragma once
#include "handler.h"

// Команда set_logger <console|file <файл>|null>: переключает получателя логов в рантайме.
class SetLoggerHandler : public Handler {
public:
    explicit SetLoggerHandler(ShopFacade& facade) : Handler(facade) {}

    std::optional<OperationResult> handle(const std::vector<std::string>& tokens) override;
};
