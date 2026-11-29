#pragma once
#include "i_log_formatter.h"

namespace logging {

// Текстовый формат: [2025-04-07 14:23:01] [INFO] [USER] add product Smartphone
class TextFormatter : public ILogFormatter {
public:
    std::string format(const LogEvent& event) const override;
};

} // namespace logging
