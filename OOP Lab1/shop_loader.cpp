#include "shop_loader.h"
#include <fstream>
#include <iterator>
#include <stdexcept>
#include "file_validator.h"
#include "shop_serializer.h"

namespace {

std::string read_line(std::istream& input) {
    std::string line;
    if (!std::getline(input, line)) {
        throw std::runtime_error("Файл сохранения повреждён: неожиданный конец заголовка");
    }
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return line;
}

} // namespace

ShopMemento ShopLoader::load(const std::string& filename) const {
    std::string validation_error;
    if (!FileValidator::validate(filename, &validation_error)) {
        throw std::runtime_error("Файл не прошёл проверку: " + validation_error);
    }

    std::ifstream input(filename, std::ios::binary);
    if (!input.is_open()) {
        throw std::runtime_error("Не удалось открыть файл сохранения '" + filename + "'");
    }

    const std::string signature = read_line(input);
    if (signature != FileValidator::kSignature) {
        throw std::runtime_error("Файл сохранения: неверная сигнатура");
    }

    int header_version = 0;
    try {
        header_version = std::stoi(read_line(input));
    }
    catch (const std::exception&) {
        throw std::runtime_error("Файл сохранения: некорректная версия в заголовке");
    }
    if (header_version != 1) {
        throw std::runtime_error("Файл сохранения: неподдерживаемая версия " +
            std::to_string(header_version));
    }

    std::uint32_t header_checksum = 0;
    try {
        header_checksum = static_cast<std::uint32_t>(std::stoul(read_line(input), nullptr, 16));
    }
    catch (const std::exception&) {
        throw std::runtime_error("Файл сохранения: некорректная контрольная сумма в заголовке");
    }

    const std::string body((std::istreambuf_iterator<char>(input)),
        std::istreambuf_iterator<char>());
    if (body.empty()) {
        throw std::runtime_error("Файл сохранения: пустое тело");
    }
    if (FileValidator::crc32(body) != header_checksum) {
        throw std::runtime_error("Файл сохранения: контрольная сумма изменилась между проверкой и чтением");
    }

    ShopMemento memento = ShopSerializer::from_json(body);
    if (memento.version != header_version) {
        throw std::runtime_error("Версия в заголовке и в JSON не совпадают");
    }
    memento.version = header_version;
    memento.checksum = header_checksum;
    return memento;
}
