#include "console_logger.h"
#include "text_formatter.h"

namespace logging {

ConsoleLogger::ConsoleLogger(std::unique_ptr<ILogFormatter> formatter, std::ostream& out)
    : formatter_(formatter ? std::move(formatter) : std::make_unique<TextFormatter>()), out_(out) {
}

void ConsoleLogger::log(const LogEvent& event) {
    write(formatter_->format(event));
}

void ConsoleLogger::setFormatter(std::unique_ptr<ILogFormatter> formatter) {
    if (formatter) formatter_ = std::move(formatter);
}

void ConsoleLogger::write(const std::string& formatted_line) {
    out_ << formatted_line << '\n';
    out_.flush();
}

} // namespace logging
