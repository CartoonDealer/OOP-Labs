#pragma once
#include <memory>
#include <string>
#include "i_logger.h"

namespace logging {

class LoggingProxy : public ILogger {
private:
    std::unique_ptr<ILogger> current_logger_;
    std::unique_ptr<ILogFormatter> formatter_;
    std::string logger_type_;
    std::string formatter_type_;

public:
    LoggingProxy(std::unique_ptr<ILogger> logger, std::unique_ptr<ILogFormatter> formatter);

    void log(const LogEvent& event) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;
    void write(const std::string& formatted_line) override;
    bool is_enabled() const override;

    void setLogger(std::unique_ptr<ILogger> logger);
    void setLoggerFromString(const std::string& type, const std::string& file_path = "");
    void setFormatterFromString(const std::string& type);

    ILogger* getLogger() const;
    const ILogFormatter* getFormatter() const;
    const std::string& getLoggerType() const;
    const std::string& getFormatterType() const;
};

} 
