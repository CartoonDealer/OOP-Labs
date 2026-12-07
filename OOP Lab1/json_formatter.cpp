#include "json_formatter.h"
#include <iomanip>
#include <sstream>

namespace logging {

std::string JsonFormatter::escape(const std::string& text) {
    std::ostringstream out;
    for (unsigned char symbol : text) {
        switch (symbol) {
        case '"': out << "\\\""; break;
        case '\\': out << "\\\\"; break;
        case '\b': out << "\\b"; break;
        case '\f': out << "\\f"; break;
        case '\n': out << "\\n"; break;
        case '\r': out << "\\r"; break;
        case '\t': out << "\\t"; break;
        default:
            if (symbol < 0x20) {
                out << "\\u" << std::hex << std::uppercase << std::setw(4)
                    << std::setfill('0') << static_cast<int>(symbol) << std::dec;
            }
            else {
                out << static_cast<char>(symbol);
            }
            break;
        }
    }
    return out.str();
}

std::string JsonFormatter::format(const LogEvent& event) const {
    return "{\"timestamp\": \"" + escape(event.timestamp) +
        "\", \"level\": \"" + log_level_to_string(event.level) +
        "\", \"source\": \"" + escape(event.source) +
        "\", \"message\": \"" + escape(event.message) + "\"}";
}

} 
