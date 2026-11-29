#include "log_formatter_factory.h"
#include <cctype>
#include <stdexcept>
#include "csv_formatter.h"
#include "json_formatter.h"
#include "text_formatter.h"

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

bool is_supported_formatter(const std::string& type) {
    const std::string normalized = normalize_type(type);
    return normalized == "text" || normalized == "json" || normalized == "csv";
}

std::unique_ptr<ILogFormatter> create_formatter(const std::string& type) {
    const std::string normalized = normalize_type(type);
    if (normalized == "text") return std::make_unique<TextFormatter>();
    if (normalized == "json") return std::make_unique<JsonFormatter>();
    if (normalized == "csv") return std::make_unique<CsvFormatter>();
    throw std::invalid_argument("Неизвестный формат логирования '" + type + "' (доступны: text, json, csv)");
}

} // namespace logging
