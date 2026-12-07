#pragma once
#include <memory>
#include "product.h"
#include "shop_memento.h"

// Явные функции преобразования Product <-> ProductData.
// Используются и при создании снимка, и при загрузке.
namespace product_io {

ProductData to_data(const Product& product);

// Создаёт конкретный Product по kind из DTO. quantity задаёт остаток
// (для складской позиции или позиции заказа).
std::shared_ptr<Product> from_data(const ProductData& data, int quantity);

} // namespace product_io
