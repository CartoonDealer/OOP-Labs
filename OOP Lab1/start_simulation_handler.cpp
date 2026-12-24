#include "start_simulation_handler.h"
#include "b2b_rules.h"
#include "b2c_rules.h"
#include "shop_facade.h"
#include "shop_system.h"
#include "simulation_controller.h"

namespace {

void resetAllSessions() {
    ShopSystem<B2CRules, 1>::resetInstance();
    ShopSystem<B2CRules, 2>::resetInstance();
    ShopSystem<B2BRules, 1>::resetInstance();
    ShopSystem<B2BRules, 2>::resetInstance();
}

std::string upper(std::string text) {
    for (char& symbol : text) {
        if (symbol >= 'a' && symbol <= 'z') symbol = static_cast<char>(symbol - 'a' + 'A');
    }
    return text;
}

} // namespace

std::optional<OperationResult> StartSimulationHandler::handle(const std::vector<std::string>& tokens) {
    if (!starts_with(tokens, "start_simulation")) return pass_to_next(tokens);
    if (tokens.size() != 3) {
        return usage_error("start_simulation <B2C|B2B> <1|2>");
    }

    const std::string mode = upper(tokens[1]);
    const std::string operatorsText = tokens[2];
    if (operatorsText != "1" && operatorsText != "2") {
        return argument_error("Количество операторов должно быть 1 или 2");
    }
    const int operators = operatorsText == "1" ? 1 : 2;

    try {
        SimulationController& controller = SimulationController::getInstance();
        controller.clear();
        resetAllSessions();

        IShopSimulation* simulation = nullptr;
        std::string description;
        if (mode == "B2C" && operators == 1) {
            auto& system = ShopSystem<B2CRules, 1>::getInstance(B2CRules());
            if (!system.initialize()) return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE, system.getLastMessage());
            simulation = &system;
            description = "B2C (1 оператор)";
        }
        else if (mode == "B2C" && operators == 2) {
            auto& system = ShopSystem<B2CRules, 2>::getInstance(B2CRules());
            if (!system.initialize()) return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE, system.getLastMessage());
            simulation = &system;
            description = "B2C (2 оператора)";
        }
        else if (mode == "B2B" && operators == 1) {
            auto& system = ShopSystem<B2BRules, 1>::getInstance(B2BRules());
            if (!system.initialize()) return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE, system.getLastMessage());
            simulation = &system;
            description = "B2B (1 оператор)";
        }
        else if (mode == "B2B" && operators == 2) {
            auto& system = ShopSystem<B2BRules, 2>::getInstance(B2BRules());
            if (!system.initialize()) return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE, system.getLastMessage());
            simulation = &system;
            description = "B2B (2 оператора)";
        }
        else {
            return argument_error("Режим должен быть B2C или B2B");
        }

        controller.setCurrent(simulation);
        return OperationResult::success("Симуляция " + description + " запущена. " +
            (simulation->isActive() ? "Выполняйте команды или next_turn." : "Сессия сразу завершилась: " + simulation->getLastMessage()));
    }
    catch (const std::exception& error) {
        return OperationResult::failure(OperationStatus::FAILED_OTHER,
            std::string("Не удалось запустить симуляцию: ") + error.what());
    }
}
