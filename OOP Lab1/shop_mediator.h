#pragma once
#include <functional>
#include <set>
#include <string>
#include <vector>
#include "compensation_log.h"
#include "delivery_service.h"
#include "delivery.h"
#include "i_logger.h"
#include "order_item_request.h"
#include "order_manager.h"
#include "payment_system.h"
#include "types.h"
#include "warehouse_manager.h"

// Посредник (паттерн "Посредник"): координирует жизненный цикл заказа между складом, менеджером заказов,
// оплатой и доставкой. Подсистемы о посреднике и друг о друге не знают: зависимость идёт в одну сторону.
//
// ---------------------------------------------------------------------------------------------
// МОДЕЛЬ РЕЗЕРВИРОВАНИЯ И СПИСАНИЯ
//   * Резерв - физическое списание остатка в момент создания заказа: остаток склада уменьшается
//     на количество из заказа, а товар переезжает в позиции заказа (OrderItem с order_id), которые
//     лежат в ячейках главного склада "в сборке". Товар в заказе - снимок (clone): смена цены
//     после оформления заказ не меняет.
//   * Деньги списываются не при создании, а при confirm_payment (create_order только проверяет баланс).
//   * ship_order выводит позиции из ячеек (статус SHIPPED) и освобождает место доставки.
//   * cancel_order возвращает остаток на склад, освобождает доставку и возвращает деньги, если заказ оплачен.
//   * Нельзя удалить товар, зарезервированный заказом в сборке (can_remove_product).
//
// ГАРАНТИИ ИСКЛЮЧЕНИЙ
//   * Ни один публичный метод посредника не выбрасывает исключения: каждый вызов подсистемы идёт через
//     call(), который превращает исключение в OperationResult с понятным статусом.
//   * Предусловия (существование товара/заказа, остаток, лимиты, доступность доставки, статус) проверяются
//     ДО первого изменения состояния.
//   * create_order и confirm_payment - "всё или ничего": на любой ветке отказа (и при is_success() == false,
//     и при исключении) выполняются компенсации в обратном порядке (CompensationLog).
//     Каждая компенсация возвращает OperationResult; если какая-то не удалась, исходная ошибка
//     дополняется списком неоткаченных шагов (в этом случае гарантия ослабляется до базовой: инварианты
//     целы, но часть изменений могла остаться, и пользователь об этом уведомлён).
//   * cancel_order после точки невозврата (статус CANCELLED) не откатывается назад, а доводится до конца;
//     шаги, которые не удалось выполнить, перечисляются в результате.
// ---------------------------------------------------------------------------------------------
class ShopMediator {
private:
    WarehouseManager& warehouse_manager_;
    OrderManager& order_manager_;
    PaymentSystem& payment_system_;
    DeliveryService& delivery_service_;
    std::shared_ptr<logging::ILogger> logger_;

    std::set<int> known_products_; // каталог, как его видит посредник (по событиям)
    int products_added_;
    int products_changed_;
    int products_removed_;

    // Граница координатора: исключение подсистемы -> OperationResult
    OperationResult call(const std::string& step, const std::function<OperationResult()>& action) const;
    // Откатывает журнал и дописывает в исходную ошибку сведения о неоткаченных шагах
    OperationResult fail_with_rollback(const OperationResult& original, CompensationLog& log) const;
    void log_event(logging::LogLevel level, const std::string& source, const std::string& message) const;

public:
    ShopMediator(WarehouseManager& warehouse_manager, OrderManager& order_manager,
        PaymentSystem& payment_system, DeliveryService& delivery_service,
        std::shared_ptr<logging::ILogger> logger = nullptr);

    void set_logger(std::shared_ptr<logging::ILogger> logger);

    // Жизненный цикл заказа
    OperationResult create_order(const std::string& customer_name,
        const std::vector<OrderItemRequest>& requests, DeliveryType delivery_type);
    OperationResult confirm_payment(int order_number);
    OperationResult pack_order(int order_number);
    OperationResult ship_order(int order_number);
    OperationResult deliver_order(int order_number);
    OperationResult cancel_order(int order_number);
    OperationResult get_statistics();

    // События склада (приходят через фасад)
    void on_product_added(int product_id);
    void on_product_changed(int product_id);
    void on_product_removed(int product_id);

    // Согласованность данных: нельзя удалить товар, зарезервированный под заказ
    OperationResult can_remove_product(int product_id) const;

    // Просмотр заказов тоже идёт через посредника, чтобы фасад не знал про OrderManager
    OperationResult list_orders() const;

    // ---- Доступ к подсистемам и снимку (лаб. 5) ----
    OrderManager& get_order_manager();
    const OrderManager& get_order_manager() const;
    PaymentSystem& get_payment_system();
    DeliveryService& get_delivery_service();
    std::shared_ptr<Order> find_order(int number) const;
    void reset_catalog(std::set<int> product_ids);
};
