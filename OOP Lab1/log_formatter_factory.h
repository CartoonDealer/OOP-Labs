#pragma once
#include <memory>
#include <string>
#include "i_log_formatter.h"

namespace logging {

bool is_supported_formatter(const std::string& type);

std::unique_ptr<ILogFormatter> create_formatter(const std::string& type);

} 
