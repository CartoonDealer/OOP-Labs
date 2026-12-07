#pragma once
#include "i_log_formatter.h"

namespace logging {

class JsonFormatter : public ILogFormatter {
public:
    std::string format(const LogEvent& event) const override;

    static std::string escape(const std::string& text);
};

} 
