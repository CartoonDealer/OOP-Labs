#include "end_simulation_handler.h"
#include "simulation_controller.h"
#include "shop_facade.h"

std::optional<OperationResult> EndSimulationHandler::handle(const std::vector<std::string>& tokens) {
    if (!starts_with(tokens, "end_simulation")) return pass_to_next(tokens);
    if (tokens.size() != 1) return usage_error("end_simulation");

    SimulationController& controller = SimulationController::getInstance();
    IShopSimulation* simulation = controller.getCurrent();
    if (!simulation) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE,
            "Симуляция не запущена");
    }

    OperationResult result = simulation->endSimulation();
    controller.clear();
    return result;
}
