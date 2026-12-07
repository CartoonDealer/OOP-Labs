#pragma once
#include <string>
#include "log_level.h"

namespace logging {

namespace sources {
inline constexpr const char* USER = "USER";
inline constexpr const char* ORDER = "ORDER";
inline constexpr const char* PRICE = "PRICE";
inline constexpr const char* WAREHOUSE = "WAREHOUSE";
inline constexpr const char* ERROR_SOURCE = "ERROR";
inline constexpr const char* SAVE = "SAVE";
inline constexpr const char* LOAD = "LOAD";
}

struct LogEvent {
    std::string timestamp;
    LogLevel level;
    std::string source;
    std::string message;

    LogEvent(LogLevel level, std::string source, std::string message);
    LogEvent(std::string timestamp, LogLevel level, std::string source, std::string message);

    static std::string getCurrentTimestamp();
};

} 
