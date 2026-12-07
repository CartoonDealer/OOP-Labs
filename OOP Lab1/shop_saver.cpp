#include "shop_saver.h"
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include "file_validator.h"
#include "shop_serializer.h"

void ShopSaver::save(const ShopMemento& memento, const std::string& filename) const {
    if (filename.empty()) {
        throw std::invalid_argument("Не указано имя файла для сохранения");
    }

    const std::string body = ShopSerializer::to_json(memento);
    const std::uint32_t checksum = FileValidator::crc32(body);

    std::ofstream output(filename, std::ios::binary | std::ios::trunc);
    if (!output.is_open()) {
        throw std::runtime_error("Не удалось открыть файл для сохранения '" + filename + "'");
    }

    output << FileValidator::kSignature << '\n'
        << memento.version << '\n'
        << std::hex << std::uppercase << std::setw(8) << std::setfill('0') << checksum << std::dec << '\n'
        << body;
    output.flush();

    if (!output) {
        throw std::runtime_error("Ошибка записи файла сохранения '" + filename + "'");
    }
}
