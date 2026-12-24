#include "next_turn_handler.h"
#include "simulation_controller.h"
#include "shop_facade.h"
#include <sstream>

std::optional<OperationResult> NextTurnHandler::handle(const std::vector<std::string>& tokens) {
    if (!starts_with(tokens, "next_turn")) return pass_to_next(tokens);
    if (tokens.size() != 1) return usage_error("next_turn");

    IShopSimulation* simulation = SimulationController::getInstance().getCurrent();
    if (!simulation) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE,
            "Симуляция не запущена. Используйте start_simulation <B2C|B2B> <1|2>");
    }

    const bool active = simulation->nextTurn();
    std::ostringstream message;
    if (active) {
        message << "Ход " << simulation->getTurn()
            << ", оператор " << (simulation->getCurrentOperator() + 1)
            << " из " << simulation->getOperatorCount();
    }
    else {
        message << "Симуляция завершена: " << simulation->getLastMessage();
        if (simulation->isVictory()) message << " ПОБЕДА";
        else if (simulation->isDefeat()) message << " ПОРАЖЕНИЕ";
        message << ", завершено заказов=" << simulation->getCompletedOrders()
            << ", оборот=" << simulation->getTurnover();
        for (int i = 0; i < simulation->getOperatorCount(); ++i) {
            message << ", очки оператора " << (i + 1) << "=" << simulation->getScore(i);
        }
    }
    return OperationResult::success(message.str());
}
