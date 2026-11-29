#pragma once
#include <memory>
#include <string>
#include "i_log_formatter.h"
#include "log_event.h"

namespace logging {

// Общий интерфейс всех логгеров. Полиморфное удаление - через виртуальный деструктор.
class ILogger {
public:
    virtual ~ILogger() = default;

    // Записать событие. Логгер сам применяет свой форматтер.
    virtual void log(const LogEvent& event) = 0;

    // Сменить форматтер (адаптер формата) у конкретного логгера.
    virtual void setFormatter(std::unique_ptr<ILogFormatter> formatter) = 0;

    // Записать уже сформированную строку. Нужен LoggingProxy: прокси форматирует
    // событие один раз и передаёт готовую строку текущему логгеру.
    virtual void write(const std::string& formatted_line) = 0;

    // Включён ли приём событий. NullLogger возвращает false; вызывающий код
    // может не строить дорогое сообщение, если журнал отключён.
    virtual bool is_enabled() const { return true; }
};

} // namespace logging
