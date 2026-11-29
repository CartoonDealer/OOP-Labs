#include "null_logger.h"

namespace logging {

void NullLogger::log(const LogEvent& event) {
    (void)event;
}

void NullLogger::setFormatter(std::unique_ptr<ILogFormatter> formatter) {
    (void)formatter;
}

void NullLogger::write(const std::string& formatted_line) {
    (void)formatted_line;
}

bool NullLogger::is_enabled() const {
    return false;
}

} // namespace logging
