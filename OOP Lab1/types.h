#pragma once
#include <string>
#include <utility>

enum class OperationStatus {
    SUCCESS,

    // 1. Ошибки валидации (парсинг, неверные аргументы)
    FAILED_INVALID_ARGUMENTS,
    FAILED_UNKNOWN_COMMAND,

    // 2. Ошибки состояния (неверное состояние для операции)
    FAILED_INVALID_STATE,

    // 3. Предметные ошибки (бизнес-логика)
    FAILED_NOT_FOUND,       // Товар/заказ не найден
    FAILED_RESERVED,        // Товар зарезервирован под заказ (нельзя удалить/изменить)
    FAILED_UNAVAILABLE,     // Доставка недоступна (нет курьеров/регион)
    FAILED_BLOCKED,         // Действие запрещено (например, отмена отправленного заказа)

    // 4. Инфраструктурные ошибки
    FAILED_INSUFFICIENT_STOCK, // Недостаточно товара на складе
    FAILED_INSUFFICIENT_FUNDS, // Недостаточно средств у клиента
    FAILED_EMPTY_HISTORY,   // Нечего отменять (пустая история)
    FAILED_OTHER            // Непредвиденная ошибка (используется только в catch)
};

inline std::string operation_status_to_string(OperationStatus status) {
    switch (status) {
    case OperationStatus::SUCCESS: return "SUCCESS";
    case OperationStatus::FAILED_INVALID_ARGUMENTS: return "FAILED_INVALID_ARGUMENTS";
    case OperationStatus::FAILED_UNKNOWN_COMMAND: return "FAILED_UNKNOWN_COMMAND";
    case OperationStatus::FAILED_INVALID_STATE: return "FAILED_INVALID_STATE";
    case OperationStatus::FAILED_NOT_FOUND: return "FAILED_NOT_FOUND";
    case OperationStatus::FAILED_RESERVED: return "FAILED_RESERVED";
    case OperationStatus::FAILED_UNAVAILABLE: return "FAILED_UNAVAILABLE";
    case OperationStatus::FAILED_BLOCKED: return "FAILED_BLOCKED";
    case OperationStatus::FAILED_INSUFFICIENT_STOCK: return "FAILED_INSUFFICIENT_STOCK";
    case OperationStatus::FAILED_INSUFFICIENT_FUNDS: return "FAILED_INSUFFICIENT_FUNDS";
    case OperationStatus::FAILED_EMPTY_HISTORY: return "FAILED_EMPTY_HISTORY";
    default: return "FAILED_OTHER";
    }
}

struct OperationResult {
    OperationStatus status;
    std::string message;
    int entity_id; // ID созданной/измененной сущности (например, товара)

    // Фабричные методы
    static OperationResult success(std::string msg = "", int id = -1) {
        return { OperationStatus::SUCCESS, std::move(msg), id };
    }

    static OperationResult failure(OperationStatus st, std::string msg) {
        return { st, std::move(msg), -1 };
    }

    // Хелпер для быстрой проверки
    bool is_success() const {
        return status == OperationStatus::SUCCESS;
    }
};