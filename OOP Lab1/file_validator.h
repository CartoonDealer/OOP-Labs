#pragma once
#include <cstdint>
#include <iosfwd>
#include <string>

// Проверка целостности файла сохранения:
// строки заголовка SHOP_SAVE_V1 / версия / CRC32, затем JSON-тело.
class FileValidator {
public:
    static constexpr const char* kSignature = "SHOP_SAVE_V1";

    static bool validate(const std::string& filename, std::string* error = nullptr);

    // Методы рассчитаны на последовательное чтение одного и того же потока:
    // сигнатура, версия, контрольная сумма.
    static bool validateSignature(std::istream& input, std::string* error = nullptr);
    static bool validateVersion(std::istream& input, std::string* error = nullptr);
    static bool validateChecksum(std::istream& input, std::string* error = nullptr);

    // Детерминированный CRC32 (полином 0xEDB88320, начальное 0xFFFFFFFF).
    static std::uint32_t crc32(const std::string& bytes);
};
