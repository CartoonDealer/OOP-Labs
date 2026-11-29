#pragma once
#include "i_log_formatter.h"

namespace logging {

// CSV-формат: timestamp;level;source;message (разделитель - точка с запятой).
// Разделители и переводы строк внутри полей заменяются пробелами,
// кавычки экранируются удвоением с обрамлением поля в кавычки.
class CsvFormatter : public ILogFormatter {
public:
    std::string format(const LogEvent& event) const override;

    // Подготовка одного поля. Открыт для тестов.
    static std::string escape_field(const std::string& field);
};

} // namespace logging
