#include "log_proxy.h"
#include <cctype>
#include <stdexcept>
#include "log_formatter_factory.h"
#include "logger_factory.h"

namespace logging {

namespace {

std::string normalize_type(const std::string& type) {
    std::string normalized;
    normalized.reserve(type.size());
    for (unsigned char symbol : type) {
        normalized.push_back(static_cast<char>(std::tolower(symbol)));
    }
    return normalized;
}

} // namespace

LoggingProxy::LoggingProxy(std::unique_ptr<ILogger> logger, std::unique_ptr<ILogFormatter> formatter)
    : current_logger_(std::move(logger)), formatter_(std::move(formatter)),
    logger_type_("custom"), formatter_type_("custom") {
    if (!current_logger_) {
        throw std::invalid_argument("LoggingProxy: не передан текущий логгер");
    }
    if (!formatter_) {
        throw std::invalid_argument("LoggingProxy: не передан форматтер");
    }
}

void LoggingProxy::log(const LogEvent& event) {
    if (!current_logger_ || !formatter_ || !current_logger_->is_enabled()) return;
    current_logger_->write(formatter_->format(event));
}

void LoggingProxy::setFormatter(std::unique_ptr<ILogFormatter> formatter) {
    if (!formatter) {
        throw std::invalid_argument("LoggingProxy: нельзя установить пустой форматтер");
    }
    formatter_ = std::move(formatter);
    formatter_type_ = "custom";
}

void LoggingProxy::write(const std::string& formatted_line) {
    if (current_logger_) current_logger_->write(formatted_line);
}

bool LoggingProxy::is_enabled() const {
    return current_logger_ && current_logger_->is_enabled();
}

void LoggingProxy::setLogger(std::unique_ptr<ILogger> logger) {
    if (!logger) {
        throw std::invalid_argument("LoggingProxy: нельзя установить пустой логгер");
    }
    // Старый логгер (например, FileLogger) уничтожается здесь: RAII закрывает его файл.
    current_logger_ = std::move(logger);
    logger_type_ = "custom";
}

void LoggingProxy::setLoggerFromString(const std::string& type, const std::string& file_path) {
    // Сначала создаём новый логгер: если открыть файл не удалось, текущий остаётся рабочим.
    std::unique_ptr<ILogger> logger = create_logger(type, file_path);
    setLogger(std::move(logger));
    logger_type_ = normalize_type(type);
}

void LoggingProxy::setFormatterFromString(const std::string& type) {
    std::unique_ptr<ILogFormatter> formatter = create_formatter(type);
    formatter_ = std::move(formatter);
    formatter_type_ = normalize_type(type);
}

ILogger* LoggingProxy::getLogger() const {
    return current_logger_.get();
}

const ILogFormatter* LoggingProxy::getFormatter() const {
    return formatter_.get();
}

const std::string& LoggingProxy::getLoggerType() const {
    return logger_type_;
}

const std::string& LoggingProxy::getFormatterType() const {
    return formatter_type_;
}

} // namespace logging
