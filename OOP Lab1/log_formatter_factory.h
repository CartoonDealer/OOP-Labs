#pragma once
#include <memory>
#include <string>
#include "i_log_formatter.h"

namespace logging {

bool is_supported_formatter(const std::string& type);

// Фабричный метод: "text" | "json" | "csv" -> конкретный адаптер.
// Неизвестный тип - std::invalid_argument (вызывающий код превращает его в OperationResult).
std::unique_ptr<ILogFormatter> create_formatter(const std::string& type);

} // namespace logging
