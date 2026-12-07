#include "save_load_demo.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <vector>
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

std::string read_file(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input.is_open()) return "";
    return std::string((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
}

void corrupt_file(const std::string& source, const std::string& target) {
    std::string bytes = read_file(source);
    if (bytes.size() < 32) {
        std::cout << "(не удалось подготовить повреждённый файл: исходный файл слишком мал)\n";
        return;
    }
    bytes.back() = static_cast<char>(bytes.back() ^ 0xFF);
    std::ofstream output(target, std::ios::binary | std::ios::trunc);
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

void remove_file(const std::string& path) {
    std::remove(path.c_str());
}

} // namespace

void SaveLoadDemo::run() {
    print_title("ЛАБ. 5: СНИМОК СОСТОЯНИЯ, СОХРАНЕНИЕ И ЗАГРУЗКА");

    const std::string shop_file = "shop1.sav";
    const std::string mid_file = "mid.sav";
    const std::string promo_file = "promo.sav";
    const std::string full_file = "full.sav";
    const std::string broken_file = "shop1_broken.sav";
    for (const auto& path : { shop_file, mid_file, promo_file, full_file, broken_file }) {
        remove_file(path);
    }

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
    // 1. Сохранение и загрузка каталога/заказов.
    // ------------------------------------------------------------------
    print_title("Сценарий 1: сохранение и загрузка полного состояния");
    run_line(facade, "add product Smartphone \"iPhone 15\" 100000 5");
    run_line(facade, "add product Laptop \"MacBook Pro\" 200000 3");
    run_line(facade, "create order \"Иван\" 1 pickup");
    run_line(facade, "save " + shop_file);
    std::cout << "\n(меняем состояние после сохранения — загрузка должна его отменить)\n";
    run_line(facade, "change price 1 111111");
    run_line(facade, "add product Food \"Молоко\" 90 10");
    run_line(facade, "load " + shop_file);
    run_line(facade, "show products");
    run_line(facade, "show orders");
    run_line(facade, "show statistics");

    // ------------------------------------------------------------------
    // 2. Сохранение в середине работы.
    // ------------------------------------------------------------------
    print_title("Сценарий 2: сохранение в середине работы и продолжение");
    run_line(facade, "save " + mid_file);
    run_line(facade, "change price 2 77777");
    run_line(facade, "show products");
    run_line(facade, "load " + mid_file);
    run_line(facade, "show products");

    // ------------------------------------------------------------------
    // 3. Повреждённый файл: валидация не пропускает загрузку.
    // ------------------------------------------------------------------
    print_title("Сценарий 3: загрузка повреждённого файла");
    corrupt_file(shop_file, broken_file);
    std::cout << "\n(в файле " << broken_file << " изменён последний байт: CRC32 не совпадёт)\n";
    run_line(facade, "load " + broken_file);
    run_line(facade, "show products");

    // ------------------------------------------------------------------
    // 4. Активные скидки в снимке.
    // ------------------------------------------------------------------
    print_title("Сценарий 4: сохранение и восстановление активных скидок");
    run_line(facade, "activate discount percent 10");
    run_line(facade, "save " + promo_file);
    run_line(facade, "activate discount free_delivery");
    run_line(facade, "show statistics");
    run_line(facade, "load " + promo_file);
    run_line(facade, "show statistics");

    // ------------------------------------------------------------------
    // 5. Полное состояние: оплата, перемещение, удаление и загрузка.
    // ------------------------------------------------------------------
    print_title("Сценарий 5: оплата, склад и заказы в снимке");
    run_line(facade, "confirm payment 1");
    run_line(facade, "move product 2 to 2");
    run_line(facade, "save " + full_file);
    run_line(facade, "cancel order 1");
    run_line(facade, "remove product 2");
    run_line(facade, "load " + full_file);
    run_line(facade, "show orders");
    run_line(facade, "show statistics");

    std::cout << "\n=== Демонстрация сохранения/загрузки завершена ===\n";
}
