#pragma once
#include <fstream>
#include <memory>
#include <string>
#include "i_logger.h"

namespace logging {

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

    void close();

    void log(const LogEvent& event) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;
    void write(const std::string& formatted_line) override;
};

} 
