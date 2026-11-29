#include "log_event.h"
#include <ctime>

namespace logging {

LogEvent::LogEvent(LogLevel level, std::string source, std::string message)
    : timestamp(getCurrentTimestamp()), level(level), source(std::move(source)), message(std::move(message)) {
}

LogEvent::LogEvent(std::string timestamp, LogLevel level, std::string source, std::string message)
    : timestamp(std::move(timestamp)), level(level), source(std::move(source)), message(std::move(message)) {
}

std::string LogEvent::getCurrentTimestamp() {
    std::time_t now = std::time(nullptr);
    std::tm local_tm{};
#ifdef _WIN32
    localtime_s(&local_tm, &now);
#else
    localtime_r(&now, &local_tm);
#endif
    char buffer[32] = {};
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S", &local_tm);
    return buffer;
}

} // namespace logging
