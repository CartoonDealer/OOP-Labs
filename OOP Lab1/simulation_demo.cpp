#include "simulation_demo.h"
#include <iostream>
#include <string>
#include "b2b_rules.h"
#include "b2c_rules.h"
#include "order.h"
#include "shop_facade.h"
#include "shop_system.h"
#include "simulation_controller.h"

namespace {

void print_title(const std::string& title) {
    std::cout << "\n==================== " << title << " ====================\n";
}

void print_system(const IShopSimulation& system, const std::string& label) {
    std::cout << label
        << ": победа=" << (system.isVictory() ? "да" : "нет")
        << ", поражение=" << (system.isDefeat() ? "да" : "нет")
        << ", ходов=" << system.getTurn()
        << ", завершено заказов=" << system.getCompletedOrders()
        << ", оборот=" << system.getTurnover()
        << ", бюджет=" << system.getBudget();
    for (int i = 0; i < system.getOperatorCount(); ++i) {
        std::cout << ", очки оператора " << (i + 1) << "=" << system.getScore(i);
    }
    std::cout << "\n";
}

void run_b2c_one() {
    print_title("Сценарий 1: B2C, один оператор");
    ShopSystem<B2CRules, 1>::resetInstance();
    auto& system = ShopSystem<B2CRules, 1>::getInstance(B2CRules());
    system.run();
    print_system(system, "B2C/1");
    std::cout << system.getLastMessage() << "\n";
}

void run_b2b_one() {
    print_title("Сценарий 2: B2B, один оператор, оборот 500 000 руб.");
    ShopSystem<B2BRules, 1>::resetInstance();
    auto& system = ShopSystem<B2BRules, 1>::getInstance(B2BRules());
    system.run();
    print_system(system, "B2B/1");
    std::cout << system.getLastMessage() << "\n";
}

void run_b2c_two() {
    print_title("Сценарий 3: B2C, два оператора (очередность и раздельные очки)");
    ShopSystem<B2CRules, 2>::resetInstance();
    auto& system = ShopSystem<B2CRules, 2>::getInstance(B2CRules());
    system.run();
    print_system(system, "B2C/2");
    const int winner = system.getWinningOperator();
    std::cout << "Лидер по очкам: " << (winner == -1 ? std::string("ничья") : "оператор " + std::to_string(winner)) << "\n";
    std::cout << system.getLastMessage() << "\n";
}

void run_state_path() {
    print_title("Сценарий 4: путь Created -> Paid -> Packed -> Shipped -> Delivered");
    ShopSystem<B2CRules, 1>::resetInstance();
    auto& system = ShopSystem<B2CRules, 1>::getInstance(B2CRules());
    if (!system.initialize()) {
        std::cout << "Ошибка запуска: " << system.getLastMessage() << "\n";
        return;
    }

    OperationResult created = system.processAction("create order \"Оператор 1\" 1:1 pickup");
    std::cout << "create order: " << (created.is_success() ? "OK" : created.message) << "\n";
    const int orderId = created.entity_id;
    auto showState = [&]() {
        auto order = system.getFacade().find_order(orderId);
        std::cout << "  состояние: " << (order ? order->get_state_name() : "нет заказа")
            << " (status=" << (order ? order_status_code(order->get_status()) : "?")
            << ", payment=" << (order ? payment_status_code(order->get_payment_status()) : "?") << ")\n";
    };
    showState();

    const char* actions[] = {
        "confirm payment 1",
        "pack order 1",
        "ship order 1",
        "deliver order 1"
    };
    for (const char* action : actions) {
        OperationResult result = system.processAction(action);
        std::cout << action << ": " << (result.is_success() ? "OK" : result.message) << "\n";
        showState();
    }
}

void run_defeat() {
    print_title("Сценарий 5: завершение симуляции по условию поражения");
    ShopSystem<B2CRules, 1>::resetInstance();
    // Нулевой бюджет — детерминированное поражение B2C (условие checkDefeat).
    auto& system = ShopSystem<B2CRules, 1>::getInstance(B2CRules(0.0, 80));
    system.run();
    print_system(system, "B2C/1 (бюджет 0)");
    std::cout << system.getLastMessage() << "\n";

    // Дополнительно показываем итоговый отчёт endSimulation.
    OperationResult report = system.endSimulation();
    std::cout << report.message << "\n";
}

} // namespace

void SimulationDemo::run() {
    SimulationController::getInstance().clear();
    print_title("ЛАБ. 6: СИМУЛЯЦИЯ С БИЗНЕС-ПРАВИЛАМИ");
    run_b2c_one();
    run_b2b_one();
    run_b2c_two();
    run_state_path();
    run_defeat();
    SimulationController::getInstance().clear();
    std::cout << "\n=== Демонстрация симуляции завершена ===\n";
}
