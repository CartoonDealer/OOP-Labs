#pragma once
#include <fstream>
#include <memory>
#include <string>
#include "i_logger.h"

namespace logging {

// RAII: файл открывается в конструкторе и закрывается в деструкторе.
// Запись сбрасывается на диск после каждой строки, поэтому файл можно читать,
// не разрушая логгер.
class FileLogger : public ILogger {
private:
    std::string path_;
    std::ofstream file_;
    std::unique_ptr<ILogFormatter> formatter_;

    static void report_io_error(const std::string& path, const std::string& details);

public:
    explicit FileLogger(const std::string& path, std::unique_ptr<ILogFormatter> formatter = nullptr);
    ~FileLogger() override;

    FileLogger(const FileLogger&) = delete;
    FileLogger& operator=(const FileLogger&) = delete;

    bool is_open() const;
    const std::string& get_path() const;

    // Явное закрытие (деструктор делает то же самое автоматически).
    // После закрытия write() сообщает об ошибке и не бросает исключение.
    void close();

    void log(const LogEvent& event) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;
    void write(const std::string& formatted_line) override;
};

} // namespace logging
