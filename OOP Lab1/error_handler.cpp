#include "error_handler.h"
#include "null_logger.h"

namespace {

std::string compose(const std::string& context, const std::string& message) {
    return context.empty() ? message : context + ": " + message;
}

} // namespace

ErrorHandler::ErrorHandler(std::shared_ptr<logging::ILogger> logger)
    : logger_(logger ? std::move(logger) : std::make_shared<logging::NullLogger>()) {
}

void ErrorHandler::report_error(const std::string& context, const std::string& message) {
    logger_->log(logging::LogEvent(logging::LogLevel::ERROR,
        logging::sources::ERROR_SOURCE, compose(context, message)));
}

void ErrorHandler::report_warning(const std::string& context, const std::string& message) {
    logger_->log(logging::LogEvent(logging::LogLevel::WARNING,
        logging::sources::ERROR_SOURCE, compose(context, message)));
}

void ErrorHandler::report_alert(const std::string& context, const std::string& message) {
    logger_->log(logging::LogEvent(logging::LogLevel::ALERT,
        logging::sources::ERROR_SOURCE, compose(context, message)));
}
