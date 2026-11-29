#include "csv_formatter.h"
#include <sstream>

namespace logging {

namespace {

std::string human_timestamp(const std::string& timestamp) {
    std::string result = timestamp;
    for (char& symbol : result) {
        if (symbol == 'T') symbol = ' ';
    }
    return result;
}

} // namespace

std::string CsvFormatter::escape_field(const std::string& field) {
    // 1. Разделитель ';' и переводы строк не должны ломать структуру CSV.
    std::string sanitized;
    sanitized.reserve(field.size());
    bool has_quote = false;
    for (char symbol : field) {
        if (symbol == ';' || symbol == '\n' || symbol == '\r') {
            sanitized.push_back(' ');
            continue;
        }
        if (symbol == '"') has_quote = true;
        sanitized.push_back(symbol);
    }

    // 2. Если остались кавычки, поле обрамляем и кавычки удваиваем.
    if (!has_quote) return sanitized;

    std::string quoted = "\"";
    for (char symbol : sanitized) {
        if (symbol == '"') quoted.push_back('"');
        quoted.push_back(symbol);
    }
    quoted.push_back('"');
    return quoted;
}

std::string CsvFormatter::format(const LogEvent& event) const {
    std::ostringstream out;
    out << escape_field(human_timestamp(event.timestamp)) << ";"
        << escape_field(log_level_to_string(event.level)) << ";"
        << escape_field(event.source) << ";"
        << escape_field(event.message);
    return out.str();
}

} // namespace logging
