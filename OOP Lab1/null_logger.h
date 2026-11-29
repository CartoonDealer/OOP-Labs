#pragma once
#include <memory>
#include "i_logger.h"

namespace logging {

// «Нулевой» логгер: ничего не делает. Нужен для отключения логирования
// без изменения клиентского кода (прокси продолжает работать).
class NullLogger : public ILogger {
public:
    NullLogger() = default;

    void log(const LogEvent& event) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;
    void write(const std::string& formatted_line) override;
    bool is_enabled() const override;
};

} // namespace logging
