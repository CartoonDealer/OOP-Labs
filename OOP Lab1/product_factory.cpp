#include "product_factory.h"
#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <vector>
#include "chemical_factory.h"
#include "food_factory.h"
#include "standard_factory.h"
#include "time_utils.h"

namespace {

struct TypeInfo {
    const char* name;
    double default_weight; // кг: в команде add product вес не задаётся
};

const std::vector<TypeInfo>& known_types() {
    static const std::vector<TypeInfo> types = {
        { "Smartphone", 0.2 }, { "Laptop", 2.5 }, { "Tablet", 0.5 }, { "Headphones", 0.3 },
        { "Food", 0.5 }, { "Chemical", 1.0 }, { "Other", 1.0 }
    };
    return types;
}

std::string to_lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
    return s;
}

const TypeInfo* find_type(const std::string& type) {
    std::string lowered = to_lower(type);
    for (const auto& info : known_types()) {
        if (to_lower(info.name) == lowered) return &info;
    }
    return nullptr;
}

const char* const k_shop_manufacturer = "Магазин";
const int k_food_shelf_life_days = 14;
const int k_chemical_shelf_life_days = 365;

} // namespace

std::string ProductFactory::normalize_type(const std::string& type) {
    const TypeInfo* info = find_type(type);
    return info ? info->name : "";
}

std::string ProductFactory::get_known_types() {
    std::string result;
    for (const auto& info : known_types()) {
        if (!result.empty()) result += ", ";
        result += info.name;
    }
    return result;
}

std::shared_ptr<Product> ProductFactory::create_product(const std::string& type, const std::string& name,
    int price, int quantity) const {
    const TypeInfo* info = find_type(type);
    if (!info) {
        throw std::invalid_argument("Неизвестный тип товара '" + type + "'. Доступные: " + get_known_types());
    }
    if (name.empty()) {
        throw std::invalid_argument("Название товара не может быть пустым");
    }

    const std::string category = info->name;
    std::shared_ptr<Product> product;
    if (category == "Food") {
        FoodFactory factory;
        product = factory.create_product("", name, k_shop_manufacturer, price, quantity, info->default_weight,
            TimeUtils::get_today(), k_food_shelf_life_days);
    }
    else if (category == "Chemical") {
        ChemicalFactory factory;
        product = factory.create_product("", name, k_shop_manufacturer, price, quantity, info->default_weight,
            TimeUtils::get_today(), k_chemical_shelf_life_days, false);
    }
    else {
        StandardFactory factory;
        product = factory.create_product("", name, k_shop_manufacturer, price, quantity, info->default_weight);
    }
    product->set_category(category);
    return product;
}
