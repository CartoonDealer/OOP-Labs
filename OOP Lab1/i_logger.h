#pragma once
#include <memory>
#include <string>
#include "i_log_formatter.h"
#include "log_event.h"

namespace logging {

class ILogger {
public:
    virtual ~ILogger() = default;

    virtual void log(const LogEvent& event) = 0;

    virtual void setFormatter(std::unique_ptr<ILogFormatter> formatter) = 0;

    virtual void write(const std::string& formatted_line) = 0;

    virtual bool is_enabled() const { return true; }
};

}
