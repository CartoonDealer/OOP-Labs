#include "product_io.h"
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include "food_product.h"
#include "household_chemical.h"
#include "standard_product.h"

namespace product_io {

ProductData to_data(const Product& product) {
    ProductData data;
    data.id = product.get_id();
    data.name = product.get_name();
    data.category = product.get_category();
    data.price = product.get_price().get_value();
    data.weight = product.get_weight().get_value();
    data.manufacturer = product.get_manufacturer();

    std::ostringstream characteristics;
    characteristics << "weight=" << data.weight << "; manufacturer=" << data.manufacturer;

    if (const auto* chemical = dynamic_cast<const HouseholdChemical*>(&product)) {
        data.kind = "Chemical";
        data.productionDate = chemical->get_production_date().to_string();
        data.shelfLifeDays = chemical->get_shelf_life_days();
        data.isToxic = chemical->get_is_toxic();
        characteristics << "; shelf_life=" << data.shelfLifeDays
            << "; toxic=" << (data.isToxic ? "true" : "false");
    }
    else if (const auto* food = dynamic_cast<const FoodProduct*>(&product)) {
        data.kind = "Food";
        data.productionDate = food->get_production_date().to_string();
        data.shelfLifeDays = food->get_shelf_life_days();
        characteristics << "; shelf_life=" << data.shelfLifeDays;
    }
    else {
        data.kind = "Standard";
    }
    data.baseCharacteristics = characteristics.str();
    return data;
}

std::shared_ptr<Product> from_data(const ProductData& data, int quantity) {
    if (data.id.empty()) throw std::invalid_argument("ProductData: пустой id товара");
    if (data.name.empty()) throw std::invalid_argument("ProductData: пустое название товара");
    if (data.price < 0) throw std::invalid_argument("ProductData: отрицательная цена товара " + data.id);
    if (data.weight < 0.0) throw std::invalid_argument("ProductData: отрицательный вес товара " + data.id);
    if (quantity < 0) throw std::invalid_argument("ProductData: отрицательное количество товара " + data.id);

    std::shared_ptr<Product> product;
    if (data.kind == "Food") {
        if (data.productionDate.empty() || data.shelfLifeDays < 0) {
            throw std::invalid_argument("ProductData: у Food не заданы дата производства/срок годности");
        }
        product = std::make_shared<FoodProduct>(data.id, data.name, data.manufacturer,
            Price(data.price), Quantity(quantity), Weight(data.weight),
            Date(data.productionDate), data.shelfLifeDays);
    }
    else if (data.kind == "Chemical") {
        if (data.productionDate.empty() || data.shelfLifeDays < 0) {
            throw std::invalid_argument("ProductData: у Chemical не заданы дата производства/срок годности");
        }
        product = std::make_shared<HouseholdChemical>(data.id, data.name, data.manufacturer,
            Price(data.price), Quantity(quantity), Weight(data.weight),
            Date(data.productionDate), data.shelfLifeDays, data.isToxic);
    }
    else if (data.kind == "Standard") {
        product = std::make_shared<StandardProduct>(data.id, data.name, data.manufacturer,
            Price(data.price), Quantity(quantity), Weight(data.weight));
    }
    else {
        throw std::invalid_argument("ProductData: неизвестный вид товара '" + data.kind + "'");
    }

    product->set_category(data.category.empty() ? "Other" : data.category);
    return product;
}

} // namespace product_io
