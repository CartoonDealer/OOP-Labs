#include <iostream>
#include <memory>
#include <string>
#include "console_logger.h"
#include "delivery_service.h"
#include "legacy_menu.h"
#include "log_proxy.h"
#include "logging_demo.h"
#include "order_manager.h"
#include "payment_system.h"
#include "save_load_demo.h"
#include "scenario_runner.h"
#include "simulation_demo.h"
#include "shop_facade.h"
#include "shop_mediator.h"
#include "text_formatter.h"
#include "warehouse.h"
#include "warehouse_manager.h"

#ifdef _WIN32
#include <windows.h>
#endif

static void print_result(const OperationResult& result) {
    if (result.is_success()) {
        if (!result.message.empty()) std::cout << result.message << "\n";
    }
    else {
        std::cout << "Ошибка: " << result.message << "\n";
    }
}

// demo - все сценарии подряд, demo 1..5 - один сценарий
static void run_demo(InputProcessor& processor, const std::string& line) {
    ScenarioRunner runner(processor);
    if (line == "demo") { runner.run_all(); return; }
    std::string arg = line.substr(5);
    if (arg == "1") runner.run_scenario_1();
    else if (arg == "2") runner.run_scenario_2();
    else if (arg == "3") runner.run_scenario_3();
    else if (arg == "4") runner.run_scenario_4();
    else if (arg == "5") runner.run_scenario_5();
    else if (arg == "logging") LoggingDemo::run();
    else if (arg == "save" || arg == "storage") SaveLoadDemo::run();
    else if (arg == "simulation" || arg == "lab6") SimulationDemo::run();
    else std::cout << "Формат: demo, demo <1-5>, demo logging, demo save или demo simulation\n";
}

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
#endif

    if (argc > 1 && std::string(argv[1]) == "--legacy") {
        return run_legacy_menu();
    }
    if (argc > 1 && std::string(argv[1]) == "--logging-demo") {
        LoggingDemo::run();
        return 0;
    }
    if (argc > 1 && std::string(argv[1]) == "--save-demo") {
        SaveLoadDemo::run();
        return 0;
    }
    if (argc > 1 && std::string(argv[1]) == "--simulation-demo") {
        SimulationDemo::run();
        return 0;
    }

    // Подсистема логирования (лаб. 4): прокси-логгер, по умолчанию консоль + текст.
    // Все подсистемы получают один и тот же прокси, поэтому смена логгера/формата
    // мгновенно действует на весь магазин.
    auto logger = std::make_shared<logging::LoggingProxy>(
        std::make_unique<logging::ConsoleLogger>(),
        std::make_unique<logging::TextFormatter>());

    // Физические склады из лаб. 1-2 (с ячейками); их номера 1..3 - это warehouse_id в команде move product
    auto main_warehouse = std::make_shared<Warehouse>("Главный склад", 100);
    auto reserve_warehouse = std::make_shared<Warehouse>("Резервный склад", 100);
    auto pickup_warehouse = std::make_shared<Warehouse>("ПВЗ", 100);

    // Подсистемы (друг о друге не знают)
    WarehouseManager warehouse_manager({ main_warehouse, reserve_warehouse, pickup_warehouse }, logger);
    OrderManager order_manager(15, logger);
    order_manager.set_warehouses({ main_warehouse, reserve_warehouse }, { pickup_warehouse });
    PaymentSystem payment_system;
    DeliveryService delivery_service;

    // Посредник знает подсистемы, фасад знает менеджер складов и посредника
    ShopMediator mediator(warehouse_manager, order_manager, payment_system, delivery_service, logger);
    ShopFacade facade(warehouse_manager, mediator, logger);

    if (argc > 1 && std::string(argv[1]) == "--demo") {
        ScenarioRunner(facade).run_all();
        LoggingDemo::run();
        SaveLoadDemo::run();
        SimulationDemo::run();
        return 0;
    }

    std::cout << "=== Интернет-магазин ===\nВведите help для списка команд, demo для демонстрации, legacy для меню лаб. 1-2, exit для выхода.\n";
    std::string line;
    while (true) {
        std::cout << "\n> ";
        if (!std::getline(std::cin, line)) break;
        if (line == "exit" || line == "quit") break;
        if (line == "legacy") { run_legacy_menu(); continue; }
        if (line == "demo" || line.rfind("demo ", 0) == 0) {
            run_demo(facade, line);
            continue;
        }
        print_result(facade.process_input(line));
    }
    return 0;
}
