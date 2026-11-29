#include "logging_demo.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include "console_logger.h"
#include "delivery_service.h"
#include "log_proxy.h"
#include "order_manager.h"
#include "payment_system.h"
#include "shop_facade.h"
#include "shop_mediator.h"
#include "text_formatter.h"
#include "warehouse.h"
#include "warehouse_manager.h"

namespace {

const char* const k_demo_log_file = "logs.json";

void print_title(const std::string& title) {
    std::cout << "\n==================== " << title << " ====================\n";
}

void run_line(ShopFacade& facade, const std::string& line) {
    std::cout << "\n> " << line << "\n";
    OperationResult result = facade.process_input(line);
    if (result.is_success()) {
        if (!result.message.empty()) std::cout << result.message << "\n";
    }
    else {
        std::cout << "Ошибка: " << result.message << "\n";
    }
}

void truncate_file(const std::string& path) {
    std::ofstream clear(path, std::ios::trunc);
}

void print_file_contents(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cout << "(не удалось открыть " << path << ")\n";
        return;
    }
    std::cout << "\n--- содержимое " << path << " ---\n";
    std::string line;
    while (std::getline(file, line)) {
        std::cout << line << "\n";
    }
    std::cout << "--- конец файла ---\n";
}

} // namespace

void LoggingDemo::run() {
    print_title("ДЕМОНСТРАЦИЯ ПОДСИСТЕМЫ ЛОГИРОВАНИЯ (лаб. 4)");

    // Отдельный магазин: демонстрация не зависит от команд, введённых до неё.
    auto main_warehouse = std::make_shared<Warehouse>("Главный склад", 100);
    auto reserve_warehouse = std::make_shared<Warehouse>("Резервный склад", 100);
    auto pickup_warehouse = std::make_shared<Warehouse>("ПВЗ", 100);

    auto logger = std::make_shared<logging::LoggingProxy>(
        std::make_unique<logging::ConsoleLogger>(),
        std::make_unique<logging::TextFormatter>());

    WarehouseManager warehouse_manager({ main_warehouse, reserve_warehouse, pickup_warehouse }, logger);
    OrderManager order_manager(15, logger);
    order_manager.set_warehouses({ main_warehouse, reserve_warehouse }, { pickup_warehouse });
    PaymentSystem payment_system;
    DeliveryService delivery_service;
    ShopMediator mediator(warehouse_manager, order_manager, payment_system, delivery_service, logger);
    ShopFacade facade(warehouse_manager, mediator, logger);

    // ------------------------------------------------------------------
    // 1. Логирование в консоль в текстовом формате.
    // ------------------------------------------------------------------
    print_title("Сценарий 1: консоль + текстовый формат");
    run_line(facade, "set_logger console");
    run_line(facade, "set_format text");
    run_line(facade, "add product Smartphone \"Demo Smartphone\" 100 2");
    run_line(facade, "create order \"Иван\" 1:1 pickup");

    // ------------------------------------------------------------------
    // 2. Логирование в файл в формате JSON.
    // ------------------------------------------------------------------
    print_title("Сценарий 2: файл + JSON");
    truncate_file(k_demo_log_file);
    run_line(facade, "set_logger file logs.json");
    run_line(facade, "set_format json");
    run_line(facade, "change price 1 850");
    std::cout << "\n(переключаемся обратно на консоль: старый FileLogger закрывается по RAII)\n";
    run_line(facade, "set_logger console");
    print_file_contents(k_demo_log_file);

    // ------------------------------------------------------------------
    // 3. Ошибка и отключение логирования (NullLogger), затем включение.
    // ------------------------------------------------------------------
    print_title("Сценарий 3: ошибка, отключение и повторное включение логирования");
    run_line(facade, "set_format text");
    std::cout << "\n(отправка неоплаченного заказа: в журнал попадёт ERROR)\n";
    run_line(facade, "ship order 1");
    run_line(facade, "set_logger null");
    std::cout << "\n(логирование отключено: отмена заказа выполнится, но в журнал не попадёт)\n";
    run_line(facade, "cancel order 1");
    std::cout << "\n(включаем консольный логгер обратно)\n";
    run_line(facade, "set_logger console");
    run_line(facade, "show statistics");

    // ------------------------------------------------------------------
    // 4. Переключение форматов на лету: CSV -> текст.
    // ------------------------------------------------------------------
    print_title("Сценарий 4: переключение форматов на лету (CSV -> текст)");
    run_line(facade, "set_format csv");
    run_line(facade, "show products");
    run_line(facade, "change price 1 900");
    run_line(facade, "set_format text");
    run_line(facade, "show products");

    std::cout << "\n=== Демонстрация логирования завершена ===\n";
}
