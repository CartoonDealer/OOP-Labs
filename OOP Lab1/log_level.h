#pragma once
#include <string>

#ifdef ERROR
#undef ERROR
#endif

namespace logging {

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

} 
