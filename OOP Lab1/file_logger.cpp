#include "file_logger.h"
#include <iostream>
#include <stdexcept>
#include "text_formatter.h"

namespace logging {

FileLogger::FileLogger(const std::string& path, std::unique_ptr<ILogFormatter> formatter)
    : path_(path),
    formatter_(formatter ? std::move(formatter) : std::make_unique<TextFormatter>()) {
    if (path_.empty()) {
        throw std::invalid_argument("FileLogger: не указано имя файла журнала");
    }

    // Режим app: не затираем предыдущие записи, создаём файл при необходимости.
    file_.open(path_, std::ios::out | std::ios::app);
    if (!file_.is_open()) {
        throw std::runtime_error("FileLogger: не удалось открыть файл журнала '" + path_ + "'");
    }
}

FileLogger::~FileLogger() {
    close();
}

void FileLogger::close() {
    if (file_.is_open()) {
        file_.flush();
        file_.close();
    }
}

void FileLogger::report_io_error(const std::string& path, const std::string& details) {
    // Логгер не должен бросать исключения из бизнес-кода: сообщаем в stderr.
    std::cerr << "[FileLogger] Ошибка работы с файлом '" << path << "': " << details << "\n";
}

bool FileLogger::is_open() const {
    return file_.is_open();
}

const std::string& FileLogger::get_path() const {
    return path_;
}

void FileLogger::log(const LogEvent& event) {
    write(formatter_->format(event));
}

void FileLogger::setFormatter(std::unique_ptr<ILogFormatter> formatter) {
    if (formatter) formatter_ = std::move(formatter);
}

void FileLogger::write(const std::string& formatted_line) {
    if (!file_.is_open()) {
        report_io_error(path_, "файл не открыт");
        return;
    }

    file_ << formatted_line << '\n';
    file_.flush();
    if (!file_) {
        report_io_error(path_, "не удалось записать строку журнала");
    }
}

} // namespace logging
