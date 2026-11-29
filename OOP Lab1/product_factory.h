#pragma once
#include <memory>
#include <string>
#include "product.h"

// Базовый класс фабрик из лаб. 1 (StandardFactory, FoodFactory, ChemicalFactory) и одновременно
// единая точка создания товара по типу для магазина (лаб. 3):
//   create_product(type, name, price, quantity)
// Тип выбирает нужную конкретную фабрику: Food -> FoodFactory, Chemical -> ChemicalFactory,
// всё остальное (Smartphone, Laptop, ...) -> StandardFactory. Конкретные фабрики лежат в .cpp,
// чтобы не было циклических include (они сами наследуются от этого класса).
class ProductFactory {
public:
    virtual ~ProductFactory() = default;

    // Создаёт товар без id (id назначает склад после успешного размещения).
    // Бросает std::invalid_argument при неизвестном типе, пустом названии или плохих числах.
    std::shared_ptr<Product> create_product(const std::string& type, const std::string& name,
        int price, int quantity) const;

    // Каноническое имя категории ("smartphone" -> "Smartphone") или пустая строка, если тип неизвестен
    static std::string normalize_type(const std::string& type);
    static std::string get_known_types();
};
