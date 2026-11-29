#pragma once
#include <string>
#include "log_level.h"

namespace logging {

// Источники событий (категории логирования). Строки попадают в поле source.
// ERROR_SOURCE назван так, чтобы не пересекаться с макросом ERROR из Windows.h.
namespace sources {
inline constexpr const char* USER = "USER";
inline constexpr const char* ORDER = "ORDER";
inline constexpr const char* PRICE = "PRICE";
inline constexpr const char* WAREHOUSE = "WAREHOUSE";
inline constexpr const char* ERROR_SOURCE = "ERROR";
}

// Одно событие журнала: метка времени + уровень + источник + сообщение.
// Метка времени хранится в ISO 8601 (YYYY-MM-DDTHH:MM:SS); текст и CSV
// заменяют 'T' на пробел при выводе.
struct LogEvent {
    std::string timestamp;
    LogLevel level;
    std::string source;
    std::string message;

    LogEvent(LogLevel level, std::string source, std::string message);
    LogEvent(std::string timestamp, LogLevel level, std::string source, std::string message);

    // Текущее локальное время в формате ISO 8601.
    static std::string getCurrentTimestamp();
};

} // namespace logging
