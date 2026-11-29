#pragma once
#include <string>

// В Windows.h макрос ERROR определён как 0 и ломает имя LogLevel::ERROR.
// Отменяем его только для этого заголовка: строковое значение уровня всё равно "ERROR".
#ifdef ERROR
#undef ERROR
#endif

namespace logging {

// Уровни важности события. В лог попадает строковое представление (INFO, WARNING, ERROR, ALERT).
enum class LogLevel {
    INFO,
    WARNING,
    ERROR,
    ALERT
};

inline std::string log_level_to_string(LogLevel level) {
    switch (level) {
    case LogLevel::INFO: return "INFO";
    case LogLevel::WARNING: return "WARNING";
    case LogLevel::ERROR: return "ERROR";
    case LogLevel::ALERT: return "ALERT";
    default: return "INFO";
    }
}

} // namespace logging
