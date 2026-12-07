#pragma once
#include <string>
#include "shop_memento.h"

// Сохраняет снимок в файл с сигнатурой/версией/CRC32.
// Файловые потоки живут по RAII: открытие в конструкторе, закрытие в деструкторе.
class ShopSaver {
public:
    void save(const ShopMemento& memento, const std::string& filename) const;
};
