#pragma once
#include "i_log_formatter.h"

namespace logging {

class CsvFormatter : public ILogFormatter {
public:
    std::string format(const LogEvent& event) const override;


    static std::string escape_field(const std::string& field);
};

} 
