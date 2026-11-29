#pragma once
#include <string>
#include "log_event.h"

namespace logging {

// Паттерн «Адаптер»: единый интерфейс преобразования события в строку.
// Конкретные адаптеры - TextFormatter, JsonFormatter, CsvFormatter.
class ILogFormatter {
public:
    virtual ~ILogFormatter() = default;

    // Преобразует событие в строку выбранного формата (без завершающего перевода строки).
    virtual std::string format(const LogEvent& event) const = 0;
};

} // namespace logging
