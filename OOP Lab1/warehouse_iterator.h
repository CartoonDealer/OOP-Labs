#pragma once
#include <map>
#include <memory>
#include <utility>
#include "cell.h"
#include "zone.h"

class WarehouseIterator {
private:
    using map_iter_type = std::map<std::pair<Zone, int>, std::shared_ptr<Cell>>::iterator;
    map_iter_type current;

public:
    explicit WarehouseIterator(map_iter_type iter) : current(iter) {}

    Cell& operator*() const { return *(current->second); }

    Cell* operator->() const { return current->second.get(); }

    WarehouseIterator& operator++() {
        ++current;
        return *this;
    }

    bool operator!=(const WarehouseIterator& other) const { return current != other.current; }
    bool operator==(const WarehouseIterator& other) const { return current == other.current; }
};