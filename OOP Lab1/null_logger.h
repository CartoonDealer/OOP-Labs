#pragma once
#include <memory>
#include "i_logger.h"

namespace logging {

class NullLogger : public ILogger {
public:
    NullLogger() = default;

    void log(const LogEvent& event) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;
    void write(const std::string& formatted_line) override;
    bool is_enabled() const override;
};

} 