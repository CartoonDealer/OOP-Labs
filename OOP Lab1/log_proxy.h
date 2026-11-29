#pragma once
#include <memory>
#include <string>
#include "i_logger.h"

namespace logging {

// Паттерн «Прокси»: тот же интерфейс ILogger, что и у настоящих логгеров,
// но вызовы делегируются текущему логгеру (console/file/null).
// Позволяет заменять логгер и формат в рантайме без изменения клиентского кода.
//
// Форматирование выполняет именно прокси (formatter_ -> format()), а готовую
// строку получает текущий логгер через ILogger::write(). Так формат применяется
// ровно один раз и сохраняется при смене логгера.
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

    // Смена получателя и формата в рантайме.
    void setLogger(std::unique_ptr<ILogger> logger);
    void setLoggerFromString(const std::string& type, const std::string& file_path = "");
    void setFormatterFromString(const std::string& type);

    ILogger* getLogger() const;
    const ILogFormatter* getFormatter() const;
    const std::string& getLoggerType() const;
    const std::string& getFormatterType() const;
};

} // namespace logging
