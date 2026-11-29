#pragma once
#include <string>

enum class OrderStatus {
    PENDING,        // Ожидает сборки
    SHIPPED,        // В пути
    AT_PICKUP_POINT,// Ожидает в ПВЗ
    AT_POST_OFFICE, // Ожидает на почте
    DELIVERED,      // Доставлено клиенту курьером
    ISSUED,         // Выдан 
    RETURNING,      // Возврат
    CANCELLED       // Отменен
};

enum class PaymentStatus {
    UNPAID,         
    PAID,           
    REFUNDED        
};

inline std::string status_to_string(OrderStatus status) {
    switch (status) {
    case OrderStatus::PENDING: return "PENDING (Сборка)";
    case OrderStatus::SHIPPED: return "SHIPPED (В пути)";
    case OrderStatus::AT_PICKUP_POINT: return "AT_PICKUP_POINT (В ПВЗ)";
    case OrderStatus::AT_POST_OFFICE: return "AT_POST_OFFICE (На почте)";
    case OrderStatus::DELIVERED: return "DELIVERED (Доставлено клиенту)";
    case OrderStatus::ISSUED: return "ISSUED (Выдан)";
    case OrderStatus::RETURNING: return "RETURNING (Возврат)";
    case OrderStatus::CANCELLED: return "CANCELLED (Отменен)";
    default: return "UNKNOWN";
    }
}

inline std::string payment_status_to_string(PaymentStatus status) {
    switch (status) {
    case PaymentStatus::UNPAID: return "ОЖИДАЕТ ОПЛАТЫ";
    case PaymentStatus::PAID: return "ОПЛАЧЕН";
    case PaymentStatus::REFUNDED: return "ВОЗВРАТ СРЕДСТВ";
    default: return "НЕИЗВЕСТНО";
    }
}

// Короткие машинные коды для журнала (JSON/CSV): PENDING, PAID, CANCELLED ...
inline std::string order_status_code(OrderStatus status) {
    switch (status) {
    case OrderStatus::PENDING: return "PENDING";
    case OrderStatus::SHIPPED: return "SHIPPED";
    case OrderStatus::AT_PICKUP_POINT: return "AT_PICKUP_POINT";
    case OrderStatus::AT_POST_OFFICE: return "AT_POST_OFFICE";
    case OrderStatus::DELIVERED: return "DELIVERED";
    case OrderStatus::ISSUED: return "ISSUED";
    case OrderStatus::RETURNING: return "RETURNING";
    case OrderStatus::CANCELLED: return "CANCELLED";
    default: return "UNKNOWN";
    }
}

inline std::string payment_status_code(PaymentStatus status) {
    switch (status) {
    case PaymentStatus::UNPAID: return "UNPAID";
    case PaymentStatus::PAID: return "PAID";
    case PaymentStatus::REFUNDED: return "REFUNDED";
    default: return "UNKNOWN";
    }
}