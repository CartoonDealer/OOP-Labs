#pragma once
#include "i_log_formatter.h"

namespace logging {

class TextFormatter : public ILogFormatter {
public:
    std::string format(const LogEvent& event) const override;
};

} 
