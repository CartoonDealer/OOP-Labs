#pragma once
#include <string>
#include "types.h"

// Общий интерфейс "обработать строку пользователя": его реализует фасад магазина.
class InputProcessor {
public:
    virtual ~InputProcessor() = default;
    virtual OperationResult process_input(const std::string& input) = 0;
};
