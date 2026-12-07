#include "shop_serializer.h"
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include "json_reader.h"

namespace {

std::string escape_string(const std::string& text) {
    std::ostringstream out;
    out << '"';
    for (unsigned char symbol : text) {
        switch (symbol) {
        case '"': out << "\\\""; break;
        case '\\': out << "\\\\"; break;
        case '\b': out << "\\b"; break;
        case '\f': out << "\\f"; break;
        case '\n': out << "\\n"; break;
        case '\r': out << "\\r"; break;
        case '\t': out << "\\t"; break;
        default:
            if (symbol < 0x20) {
                out << "\\u" << std::hex << std::uppercase << std::setw(4)
                    << std::setfill('0') << static_cast<int>(symbol) << std::dec;
            }
            else {
                out << static_cast<char>(symbol);
            }
            break;
        }
    }
    out << '"';
    return out.str();
}

std::string number(double value) {
    std::ostringstream out;
    out << std::setprecision(10) << value;
    return out.str();
}

template <typename T, typename F>
std::string array_json(const std::vector<T>& items, F to_json) {
    std::string result = "[";
    for (size_t i = 0; i < items.size(); ++i) {
        if (i != 0) result += ", ";
        result += to_json(items[i]);
    }
    result += "]";
    return result;
}

std::string product_json(const ProductData& data) {
    std::ostringstream out;
    out << "{"
        << "\"id\": " << escape_string(data.id)
        << ", \"name\": " << escape_string(data.name)
        << ", \"category\": " << escape_string(data.category)
        << ", \"price\": " << data.price
        << ", \"weight\": " << number(data.weight)
        << ", \"manufacturer\": " << escape_string(data.manufacturer)
        << ", \"baseCharacteristics\": " << escape_string(data.baseCharacteristics)
        << ", \"kind\": " << escape_string(data.kind)
        << ", \"productionDate\": " << escape_string(data.productionDate)
        << ", \"shelfLifeDays\": " << data.shelfLifeDays
        << ", \"isToxic\": " << (data.isToxic ? "true" : "false")
        << "}";
    return out.str();
}

std::string warehouse_json(const WarehouseData& data) {
    std::ostringstream out;
    out << "{\"id\": " << data.id
        << ", \"address\": " << escape_string(data.address)
        << ", \"totalCells\": " << data.totalCells
        << ", \"nextStockItemNumber\": " << data.nextStockItemNumber
        << "}";
    return out.str();
}

std::string stock_json(const WarehouseStockData& data) {
    std::ostringstream out;
    out << "{\"warehouseId\": " << data.warehouseId
        << ", \"productId\": " << data.productId
        << ", \"quantity\": " << data.quantity
        << "}";
    return out.str();
}

std::string order_item_json(const OrderItemData& data) {
    std::ostringstream out;
    out << "{\"productId\": " << data.productId
        << ", \"quantity\": " << data.quantity
        << ", \"priceAtOrder\": " << data.priceAtOrder
        << "}";
    return out.str();
}

std::string order_json(const OrderData& data) {
    std::ostringstream out;
    out << "{"
        << "\"id\": " << escape_string(data.id)
        << ", \"customer\": " << escape_string(data.customer)
        << ", \"items\": " << array_json(data.items, order_item_json)
        << ", \"status\": " << escape_string(data.status)
        << ", \"paymentStatus\": " << escape_string(data.paymentStatus)
        << ", \"deliveryType\": " << escape_string(data.deliveryType)
        << ", \"createdAt\": " << escape_string(data.createdAt)
        << ", \"appliedDiscounts\": " << array_json(data.appliedDiscounts,
            [](const std::string& item) { return escape_string(item); })
        << ", \"discountAmount\": " << number(data.discountAmount)
        << ", \"freeDelivery\": " << (data.freeDelivery ? "true" : "false")
        << ", \"pendingCashback\": " << data.pendingCashback
        << "}";
    return out.str();
}

std::string discount_json(const DiscountData& data) {
    std::ostringstream out;
    out << "{"
        << "\"type\": " << escape_string(data.type)
        << ", \"percent\": " << data.percent
        << ", \"cashbackRate\": " << data.cashbackRate
        << ", \"isActive\": " << (data.isActive ? "true" : "false")
        << ", \"validUntil\": " << escape_string(data.validUntil)
        << "}";
    return out.str();
}

std::string settings_json(const ShopSettingsData& data) {
    std::ostringstream out;
    out << "{\"maxActiveOrders\": " << data.maxActiveOrders
        << ", \"warehouseLoadLimit\": " << data.warehouseLoadLimit
        << ", \"defaultDeliveryType\": " << escape_string(data.defaultDeliveryType)
        << ", \"region\": " << escape_string(data.region)
        << ", \"vatRate\": " << number(data.vatRate)
        << "}";
    return out.str();
}

std::string customer_json(const CustomerData& data) {
    std::ostringstream out;
    out << "{\"id\": " << escape_string(data.id)
        << ", \"fullName\": " << escape_string(data.fullName)
        << ", \"region\": " << escape_string(data.region)
        << ", \"walletBalance\": " << number(data.walletBalance)
        << ", \"bonusPoints\": " << data.bonusPoints
        << "}";
    return out.str();
}

std::string delivery_json(const DeliveryStateData& data) {
    std::ostringstream out;
    out << "{\"couriersFree\": " << data.couriersFree
        << ", \"pickupFree\": " << data.pickupFree
        << ", \"postFree\": " << data.postFree
        << ", \"couriersCapacity\": " << data.couriersCapacity
        << ", \"pickupCapacity\": " << data.pickupCapacity
        << ", \"postCapacity\": " << data.postCapacity
        << "}";
    return out.str();
}

// ------------------------------------------------------------
// Чтение DTO
// ------------------------------------------------------------

ProductData read_product(JsonReader& reader) {
    ProductData data;
    reader.expect('{');
    while (reader.peek() != '}') {
        const std::string key = reader.read_key();
        if (key == "id") data.id = reader.read_string();
        else if (key == "name") data.name = reader.read_string();
        else if (key == "category") data.category = reader.read_string();
        else if (key == "price") data.price = reader.read_int();
        else if (key == "weight") data.weight = reader.read_double();
        else if (key == "manufacturer") data.manufacturer = reader.read_string();
        else if (key == "baseCharacteristics") data.baseCharacteristics = reader.read_string();
        else if (key == "kind") data.kind = reader.read_string();
        else if (key == "productionDate") data.productionDate = reader.read_string();
        else if (key == "shelfLifeDays") data.shelfLifeDays = reader.read_int();
        else if (key == "isToxic") data.isToxic = reader.read_bool();
        else reader.skip_value();
        if (reader.consume(',')) continue;
        break;
    }
    reader.expect('}');
    return data;
}

WarehouseData read_warehouse(JsonReader& reader) {
    WarehouseData data;
    reader.expect('{');
    while (reader.peek() != '}') {
        const std::string key = reader.read_key();
        if (key == "id") data.id = reader.read_int();
        else if (key == "address") data.address = reader.read_string();
        else if (key == "totalCells") data.totalCells = reader.read_int();
        else if (key == "nextStockItemNumber") data.nextStockItemNumber = reader.read_int();
        else reader.skip_value();
        if (reader.consume(',')) continue;
        break;
    }
    reader.expect('}');
    return data;
}

WarehouseStockData read_stock(JsonReader& reader) {
    WarehouseStockData data;
    reader.expect('{');
    while (reader.peek() != '}') {
        const std::string key = reader.read_key();
        if (key == "warehouseId") data.warehouseId = reader.read_int();
        else if (key == "productId") data.productId = reader.read_int();
        else if (key == "quantity") data.quantity = reader.read_int();
        else reader.skip_value();
        if (reader.consume(',')) continue;
        break;
    }
    reader.expect('}');
    return data;
}

OrderItemData read_order_item(JsonReader& reader) {
    OrderItemData data;
    reader.expect('{');
    while (reader.peek() != '}') {
        const std::string key = reader.read_key();
        if (key == "productId") data.productId = reader.read_int();
        else if (key == "quantity") data.quantity = reader.read_int();
        else if (key == "priceAtOrder") data.priceAtOrder = reader.read_int();
        else reader.skip_value();
        if (reader.consume(',')) continue;
        break;
    }
    reader.expect('}');
    return data;
}

OrderData read_order(JsonReader& reader) {
    OrderData data;
    reader.expect('{');
    while (reader.peek() != '}') {
        const std::string key = reader.read_key();
        if (key == "id") data.id = reader.read_string();
        else if (key == "customer") data.customer = reader.read_string();
        else if (key == "items") {
            reader.expect('[');
            if (!reader.consume(']')) {
                do {
                    data.items.push_back(read_order_item(reader));
                } while (reader.consume(','));
                reader.expect(']');
            }
        }
        else if (key == "status") data.status = reader.read_string();
        else if (key == "paymentStatus") data.paymentStatus = reader.read_string();
        else if (key == "deliveryType") data.deliveryType = reader.read_string();
        else if (key == "createdAt") data.createdAt = reader.read_string();
        else if (key == "appliedDiscounts") {
            reader.expect('[');
            if (!reader.consume(']')) {
                do {
                    data.appliedDiscounts.push_back(reader.read_string());
                } while (reader.consume(','));
                reader.expect(']');
            }
        }
        else if (key == "discountAmount") data.discountAmount = reader.read_double();
        else if (key == "freeDelivery") data.freeDelivery = reader.read_bool();
        else if (key == "pendingCashback") data.pendingCashback = reader.read_int();
        else reader.skip_value();
        if (reader.consume(',')) continue;
        break;
    }
    reader.expect('}');
    return data;
}

DiscountData read_discount(JsonReader& reader) {
    DiscountData data;
    reader.expect('{');
    while (reader.peek() != '}') {
        const std::string key = reader.read_key();
        if (key == "type") data.type = reader.read_string();
        else if (key == "percent") data.percent = reader.read_int();
        else if (key == "cashbackRate") data.cashbackRate = reader.read_int();
        else if (key == "isActive") data.isActive = reader.read_bool();
        else if (key == "validUntil") data.validUntil = reader.read_string();
        else reader.skip_value();
        if (reader.consume(',')) continue;
        break;
    }
    reader.expect('}');
    return data;
}

ShopSettingsData read_settings(JsonReader& reader) {
    ShopSettingsData data;
    reader.expect('{');
    while (reader.peek() != '}') {
        const std::string key = reader.read_key();
        if (key == "maxActiveOrders") data.maxActiveOrders = reader.read_int();
        else if (key == "warehouseLoadLimit") data.warehouseLoadLimit = reader.read_int();
        else if (key == "defaultDeliveryType") data.defaultDeliveryType = reader.read_string();
        else if (key == "region") data.region = reader.read_string();
        else if (key == "vatRate") data.vatRate = reader.read_double();
        else reader.skip_value();
        if (reader.consume(',')) continue;
        break;
    }
    reader.expect('}');
    return data;
}

CustomerData read_customer(JsonReader& reader) {
    CustomerData data;
    reader.expect('{');
    while (reader.peek() != '}') {
        const std::string key = reader.read_key();
        if (key == "id") data.id = reader.read_string();
        else if (key == "fullName") data.fullName = reader.read_string();
        else if (key == "region") data.region = reader.read_string();
        else if (key == "walletBalance") data.walletBalance = reader.read_double();
        else if (key == "bonusPoints") data.bonusPoints = reader.read_int();
        else reader.skip_value();
        if (reader.consume(',')) continue;
        break;
    }
    reader.expect('}');
    return data;
}

DeliveryStateData read_delivery(JsonReader& reader) {
    DeliveryStateData data;
    reader.expect('{');
    while (reader.peek() != '}') {
        const std::string key = reader.read_key();
        if (key == "couriersFree") data.couriersFree = reader.read_int();
        else if (key == "pickupFree") data.pickupFree = reader.read_int();
        else if (key == "postFree") data.postFree = reader.read_int();
        else if (key == "couriersCapacity") data.couriersCapacity = reader.read_int();
        else if (key == "pickupCapacity") data.pickupCapacity = reader.read_int();
        else if (key == "postCapacity") data.postCapacity = reader.read_int();
        else reader.skip_value();
        if (reader.consume(',')) continue;
        break;
    }
    reader.expect('}');
    return data;
}

template <typename T, typename F>
std::vector<T> read_array(JsonReader& reader, F read_one) {
    std::vector<T> result;
    reader.expect('[');
    if (reader.consume(']')) return result;
    do {
        result.push_back(read_one(reader));
    } while (reader.consume(','));
    reader.expect(']');
    return result;
}

} // namespace

std::string ShopSerializer::to_json(const ShopMemento& memento) {
    std::ostringstream out;
    out << "{\n"
        << "  \"version\": " << memento.version << ",\n"
        << "  \"savedAt\": " << escape_string(memento.savedAt) << ",\n"
        << "  \"products\": " << array_json(memento.productsData, product_json) << ",\n"
        << "  \"warehouses\": " << array_json(memento.warehousesData, warehouse_json) << ",\n"
        << "  \"stock\": " << array_json(memento.warehouseStock, stock_json) << ",\n"
        << "  \"orders\": " << array_json(memento.ordersData, order_json) << ",\n"
        << "  \"discounts\": " << array_json(memento.activeDiscounts, discount_json) << ",\n"
        << "  \"settings\": " << settings_json(memento.shopSettings) << ",\n"
        << "  \"customers\": " << array_json(memento.customersData, customer_json) << ",\n"
        << "  \"delivery\": " << delivery_json(memento.deliveryState) << ",\n"
        << "  \"nextProductId\": " << memento.nextProductId << ",\n"
        << "  \"nextOrderId\": " << memento.nextOrderId << ",\n"
        << "  \"nextCustomerNumber\": " << memento.nextCustomerNumber << ",\n"
        << "  \"turnover\": " << number(memento.turnover) << "\n"
        << "}\n";
    return out.str();
}

ShopMemento ShopSerializer::from_json(const std::string& json) {
    JsonReader reader(json);
    ShopMemento memento;

    reader.expect('{');
    while (reader.peek() != '}') {
        const std::string key = reader.read_key();
        if (key == "version") memento.version = reader.read_int();
        else if (key == "savedAt") memento.savedAt = reader.read_string();
        else if (key == "products") memento.productsData = read_array<ProductData>(reader, read_product);
        else if (key == "warehouses") memento.warehousesData = read_array<WarehouseData>(reader, read_warehouse);
        else if (key == "stock") memento.warehouseStock = read_array<WarehouseStockData>(reader, read_stock);
        else if (key == "orders") memento.ordersData = read_array<OrderData>(reader, read_order);
        else if (key == "discounts") memento.activeDiscounts = read_array<DiscountData>(reader, read_discount);
        else if (key == "settings") memento.shopSettings = read_settings(reader);
        else if (key == "customers") memento.customersData = read_array<CustomerData>(reader, read_customer);
        else if (key == "delivery") memento.deliveryState = read_delivery(reader);
        else if (key == "nextProductId") memento.nextProductId = reader.read_int();
        else if (key == "nextOrderId") memento.nextOrderId = reader.read_int();
        else if (key == "nextCustomerNumber") memento.nextCustomerNumber = reader.read_int();
        else if (key == "turnover") memento.turnover = reader.read_double();
        else reader.skip_value();
        if (reader.consume(',')) continue;
        break;
    }
    reader.expect('}');
    reader.expect_end();

    if (memento.version != 1) {
        throw std::runtime_error("Неподдерживаемая версия снимка: " + std::to_string(memento.version));
    }
    return memento;
}
