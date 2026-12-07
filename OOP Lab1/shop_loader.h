#pragma once
#include <string>
#include "shop_memento.h"

// Загружает и проверяет снимок. При любой ошибке бросает std::runtime_error
// и не отдаёт частично заполненный ShopMemento.
class ShopLoader {
public:
    ShopMemento load(const std::string& filename) const;
};
