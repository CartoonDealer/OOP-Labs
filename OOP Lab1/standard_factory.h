#pragma once
#include "product_factory.h"
#include "standard_product.h"
#include <memory>
#include <string>

class StandardFactory : public ProductFactory {
public:
    std::shared_ptr<Product> create_product(const std::string& id, const std::string& name,
        const std::string& manufacturer, 
        int price, int quantity, double weight) const;
};