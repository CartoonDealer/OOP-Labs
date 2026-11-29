#pragma once
#include <string>
#include <memory>
#include <iostream>
#include "price.h"
#include "quantity.h"
#include "weight.h"
#include "date.h"

class Product {
protected:
    std::string id;
    std::string name;
    std::string manufacturer; 
    Price price;
    Quantity quantity;
    Weight weight;
    std::string category; // категория для магазина: Smartphone, Laptop, Food, Chemical, Other ...

public:
    Product(const std::string& id, const std::string& name, const std::string& manufacturer,
        const Price& price, const Quantity& quantity, const Weight& weight);

    virtual ~Product() = default;

    std::string get_id() const;
    std::string get_name() const;
    std::string get_manufacturer() const; 
    Price get_price() const;
    Quantity get_quantity() const;
    Weight get_weight() const;
    std::string get_category() const;

    void set_id(const std::string& new_id);
    void set_category(const std::string& new_category);
    void set_price(const Price& new_price);
    void change_price(int new_price);      // лаб. 3: задать новую цену числом
    void set_quantity(int new_quantity);   // лаб. 3: привести остаток к значению склада
    void change_quantity(int delta);

    virtual bool is_expired(const Date& current_date) const { return false; }
    virtual std::unique_ptr<Product> clone() const = 0;
    virtual void print(std::ostream& os) const = 0;

    // Единое строковое представление товара: используется в логах и в UI.
    // Виртуальный print() выбирает формат по конкретному типу товара.
    friend std::ostream& operator<<(std::ostream& os, const Product& product);
};

std::ostream& operator<<(std::ostream& os, const Product& product);