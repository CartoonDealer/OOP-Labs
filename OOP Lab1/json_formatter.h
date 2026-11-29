#pragma once
#include "i_log_formatter.h"

namespace logging {

// JSON-формат (одна запись - один объект в строке):
// {"timestamp": "2025-04-07T14:23:01", "level": "INFO", "source": "USER", "message": "..."}
// Специальные символы в значениях экранируются.
class JsonFormatter : public ILogFormatter {
public:
    std::string format(const LogEvent& event) const override;

    // Экранирование строки по правилам JSON. Открыт для тестов.
    static std::string escape(const std::string& text);
};

} // namespace logging
