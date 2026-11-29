#pragma once
#include <iostream>
#include <memory>
#include <ostream>
#include "i_logger.h"

namespace logging {

// Пишет строки в стандартный вывод (или в переданный поток - удобно для тестов).
class ConsoleLogger : public ILogger {
private:
    std::unique_ptr<ILogFormatter> formatter_;
    std::ostream& out_;

public:
    explicit ConsoleLogger(std::unique_ptr<ILogFormatter> formatter = nullptr,
        std::ostream& out = std::cout);

    void log(const LogEvent& event) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;
    void write(const std::string& formatted_line) override;
};

} // namespace logging
