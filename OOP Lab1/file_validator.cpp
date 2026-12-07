#include "file_validator.h"
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace {

void set_error(std::string* error, const std::string& message) {
    if (error) *error = message;
}

std::string read_line(std::istream& input) {
    std::string line;
    if (!std::getline(input, line)) return "";
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return line;
}

} // namespace

std::uint32_t FileValidator::crc32(const std::string& bytes) {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (unsigned char byte : bytes) {
        crc ^= static_cast<std::uint32_t>(byte);
        for (int bit = 0; bit < 8; ++bit) {
            if ((crc & 1u) != 0u) crc = (crc >> 1) ^ 0xEDB88320u;
            else crc >>= 1;
        }
    }
    return ~crc;
}

bool FileValidator::validateSignature(std::istream& input, std::string* error) {
    const std::string line = read_line(input);
    if (line != kSignature) {
        set_error(error, "Неверная сигнатура файла: ожидалась '" + std::string(kSignature) +
            "', получена '" + line + "'");
        return false;
    }
    return true;
}

bool FileValidator::validateVersion(std::istream& input, std::string* error) {
    const std::string line = read_line(input);
    try {
        const int version = std::stoi(line);
        if (version != 1) {
            set_error(error, "Неподдерживаемая версия файла: " + std::to_string(version));
            return false;
        }
    }
    catch (const std::exception&) {
        set_error(error, "Некорректная версия файла: '" + line + "'");
        return false;
    }
    return true;
}

bool FileValidator::validateChecksum(std::istream& input, std::string* error) {
    const std::string checksum_line = read_line(input);
    std::uint32_t expected = 0;
    try {
        size_t consumed = 0;
        expected = static_cast<std::uint32_t>(std::stoul(checksum_line, &consumed, 16));
        if (consumed != checksum_line.size()) throw std::invalid_argument("checksum");
    }
    catch (const std::exception&) {
        set_error(error, "Некорректная контрольная сумма в заголовке: '" + checksum_line + "'");
        return false;
    }

    const std::string body((std::istreambuf_iterator<char>(input)),
        std::istreambuf_iterator<char>());
    if (body.empty()) {
        set_error(error, "Файл не содержит тела снимка");
        return false;
    }

    const std::uint32_t actual = crc32(body);
    if (actual != expected) {
        set_error(error, "Контрольная сумма не совпала: ожидалась " + std::to_string(expected) +
            ", вычислена " + std::to_string(actual));
        return false;
    }
    return true;
}

bool FileValidator::validate(const std::string& filename, std::string* error) {
    std::ifstream input(filename, std::ios::binary);
    if (!input.is_open()) {
        set_error(error, "Не удалось открыть файл сохранения '" + filename + "'");
        return false;
    }
    if (!validateSignature(input, error)) return false;
    if (!validateVersion(input, error)) return false;
    if (!validateChecksum(input, error)) return false;
    return true;
}
