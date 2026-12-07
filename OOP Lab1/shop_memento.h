#pragma once
#include <cstdint>
#include <string>
#include <vector>

// ============================================================
// DTO для снимка состояния магазина (лабораторная №5).
// Структуры намеренно не зависят от классов предметной области:
// сначала строится независимый снимок, проверяется и только потом
// заменяет рабочую модель.
// ============================================================

struct ProductData {
    std::string id;
    std::string name;
    std::string category;
    int price = 0;
    double weight = 0.0;
    std::string manufacturer;
    std::string baseCharacteristics;
    std::string kind = "Standard"; // Standard | Food | Chemical
    std::string productionDate;    // YYYY-MM-DD для Food/Chemical
    int shelfLifeDays = 0;
    bool isToxic = false;
};

struct WarehouseData {
    int id = 0; // 1..N, как warehouse_id в командах
    std::string address;
    int totalCells = 0;
    int nextStockItemNumber = 1;
};

struct WarehouseStockData {
    int warehouseId = 0;
    int productId = 0;
    int quantity = 0;
};

struct OrderItemData {
    int productId = 0;
    int quantity = 0;
    int priceAtOrder = 0;
};

struct OrderData {
    std::string id;
    std::string customer;
    std::vector<OrderItemData> items;
    std::string status;        // PENDING, SHIPPED, ...
    std::string paymentStatus; // UNPAID, PAID, REFUNDED
    std::string deliveryType;  // courier, pickup, post
    std::string createdAt;
    std::vector<std::string> appliedDiscounts;
    double discountAmount = 0.0;
    bool freeDelivery = false;
    int pendingCashback = 0;
};

struct DiscountData {
    std::string type; // percent | cashback | free_delivery
    int percent = 0;
    int cashbackRate = 0;
    bool isActive = true;
    std::string validUntil;
};

struct ShopSettingsData {
    int maxActiveOrders = 15;
    int warehouseLoadLimit = 1000;
    std::string defaultDeliveryType = "pickup";
    std::string region = "СПб";
    double vatRate = 0.0;
};

struct CustomerData {
    std::string id;
    std::string fullName;
    std::string region;
    double walletBalance = 0.0;
    int bonusPoints = 0;
};

struct DeliveryStateData {
    int couriersFree = 3;
    int pickupFree = 5;
    int postFree = 10;
    int couriersCapacity = 3;
    int pickupCapacity = 5;
    int postCapacity = 10;
};

// Полный снимок. version/checksum относятся к формату файла,
// остальные поля - к состоянию магазина.
struct ShopMemento {
    std::string savedAt;
    std::vector<ProductData> productsData;
    std::vector<WarehouseData> warehousesData;
    std::vector<WarehouseStockData> warehouseStock;
    std::vector<OrderData> ordersData;
    std::vector<DiscountData> activeDiscounts;
    ShopSettingsData shopSettings;
    std::vector<CustomerData> customersData;
    DeliveryStateData deliveryState;

    // Служебные счётчики, чтобы после загрузки не переиспользовать ID.
    int nextProductId = 1;
    int nextOrderId = 1;
    int nextCustomerNumber = 1;
    double turnover = 0.0;

    int version = 1;
    std::uint32_t checksum = 0;
};
