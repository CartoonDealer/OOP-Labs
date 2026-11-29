#pragma once
#include <memory>
#include <string>
#include "i_logger.h"

namespace logging {

bool is_supported_logger(const std::string& type);

// Фабричный метод: "console" | "file" | "null" -> конкретный логгер.
// Для "file" имя файла обязательно; ошибка открытия - std::runtime_error.
std::unique_ptr<ILogger> create_logger(const std::string& type, const std::string& file_path = "");

} // namespace logging
