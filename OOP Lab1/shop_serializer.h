#pragma once
#include <string>
#include "shop_memento.h"

// Явные функции сериализации/десериализации снимка в JSON.
class ShopSerializer {
public:
    static std::string to_json(const ShopMemento& memento);
    static ShopMemento from_json(const std::string& json);
};
