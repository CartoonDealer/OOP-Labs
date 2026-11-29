#pragma once
#include "warehouse.h"
#include "standard_factory.h"
#include "food_factory.h"
#include "chemical_factory.h"
#include "date.h"
#include <string>
#include <vector>

class WarehouseInitializer {
public:
    static void populate_stock(Warehouse& wh, StandardFactory& sf, FoodFactory& ff, ChemicalFactory& cf,
        const Date& today, const std::vector<std::string>& manufacturers);

    static void populate_internal_main(Warehouse& wh, StandardFactory& sf);

    static void populate_internal_pvz(Warehouse& wh, StandardFactory& sf);
};