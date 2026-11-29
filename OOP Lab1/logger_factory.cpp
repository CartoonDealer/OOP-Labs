#include "logger_factory.h"
#include <cctype>
#include <stdexcept>
#include "console_logger.h"
#include "file_logger.h"
#include "null_logger.h"

namespace logging {

namespace {

std::string normalize_type(const std::string& type) {
    std::string normalized;
    normalized.reserve(type.size());
    for (unsigned char symbol : type) {
        normalized.push_back(static_cast<char>(std::tolower(symbol)));
    }
    return normalized;
}

} // namespace

bool is_supported_logger(const std::string& type) {
    const std::string normalized = normalize_type(type);
    return normalized == "console" || normalized == "file" || normalized == "null";
}

std::unique_ptr<ILogger> create_logger(const std::string& type, const std::string& file_path) {
    const std::string normalized = normalize_type(type);
    if (normalized == "console") return std::make_unique<ConsoleLogger>();
    if (normalized == "null") return std::make_unique<NullLogger>();
    if (normalized == "file") {
        if (file_path.empty()) {
            throw std::invalid_argument("Для логгера file нужно имя файла: set_logger file <имя файла>");
        }
        return std::make_unique<FileLogger>(file_path);
    }
    throw std::invalid_argument("Неизвестный тип логгера '" + type + "' (доступны: console, file, null)");
}

} // namespace logging
