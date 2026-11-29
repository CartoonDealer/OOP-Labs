#include "text_formatter.h"
#include <sstream>

namespace logging {

namespace {

// В журнале удобнее "YYYY-MM-DD HH:MM:SS", чем ISO-разделитель 'T'.
std::string human_timestamp(const std::string& timestamp) {
    std::string result = timestamp;
    for (char& symbol : result) {
        if (symbol == 'T') symbol = ' ';
    }
    return result;
}

} // namespace

std::string TextFormatter::format(const LogEvent& event) const {
    std::ostringstream out;
    out << "[" << human_timestamp(event.timestamp) << "] ["
        << log_level_to_string(event.level) << "] [" << event.source << "] "
        << event.message;
    return out.str();
}

} // namespace logging
