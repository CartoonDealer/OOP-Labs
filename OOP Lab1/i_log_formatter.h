#pragma once
#include <string>
#include "log_event.h"

namespace logging {

class ILogFormatter {
public:
    virtual ~ILogFormatter() = default;

    virtual std::string format(const LogEvent& event) const = 0;
};

} 
