#pragma once
#include <memory>
#include <string>
#include "i_logger.h"

// Обработчик ошибок: единая точка записи ошибок и предупреждений в журнал
// (источник ERROR, уровень ERROR/WARNING/ALERT).
class ErrorHandler {
private:
    std::shared_ptr<logging::ILogger> logger_;

public:
    explicit ErrorHandler(std::shared_ptr<logging::ILogger> logger = nullptr);

    void report_error(const std::string& context, const std::string& message);
    void report_warning(const std::string& context, const std::string& message);
    void report_alert(const std::string& context, const std::string& message);
};
