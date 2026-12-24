#include "simulation_controller.h"

SimulationController& SimulationController::getInstance() {
    static SimulationController controller;
    return controller;
}

void SimulationController::setCurrent(IShopSimulation* simulation) {
    current_ = simulation;
}

IShopSimulation* SimulationController::getCurrent() const {
    return current_;
}

void SimulationController::clear() {
    current_ = nullptr;
}
