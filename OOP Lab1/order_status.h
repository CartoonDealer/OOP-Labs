#pragma once
#include <string>

enum class OrderStatus {
    PENDING,        // Ожидает сборки (Created/Paid)
    PACKED,         // Упакован (лаб. 6)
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
    case OrderStatus::PACKED: return "PACKED (Упакован)";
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
    case OrderStatus::PACKED: return "PACKED";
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

inline bool order_status_from_code(const std::string& code, OrderStatus& out) {
    if (code == "PENDING") { out = OrderStatus::PENDING; return true; }
    if (code == "PACKED") { out = OrderStatus::PACKED; return true; }
    if (code == "SHIPPED") { out = OrderStatus::SHIPPED; return true; }
    if (code == "AT_PICKUP_POINT") { out = OrderStatus::AT_PICKUP_POINT; return true; }
    if (code == "AT_POST_OFFICE") { out = OrderStatus::AT_POST_OFFICE; return true; }
    if (code == "DELIVERED") { out = OrderStatus::DELIVERED; return true; }
    if (code == "ISSUED") { out = OrderStatus::ISSUED; return true; }
    if (code == "RETURNING") { out = OrderStatus::RETURNING; return true; }
    if (code == "CANCELLED") { out = OrderStatus::CANCELLED; return true; }
    return false;
}

inline bool payment_status_from_code(const std::string& code, PaymentStatus& out) {
    if (code == "UNPAID") { out = PaymentStatus::UNPAID; return true; }
    if (code == "PAID") { out = PaymentStatus::PAID; return true; }
    if (code == "REFUNDED") { out = PaymentStatus::REFUNDED; return true; }
    return false;
}