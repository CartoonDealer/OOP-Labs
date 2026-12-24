#pragma once
#include "i_shop_simulation.h"

// Текущая учебная сессия симуляции (для команд start_simulation / next_turn /
// end_simulation в цепочке обязанностей). Ссылается на Singleton ShopSystem,
// но сама не владеет им.
class SimulationController {
public:
    static SimulationController& getInstance();

    void setCurrent(IShopSimulation* simulation);
    IShopSimulation* getCurrent() const;
    void clear();

private:
    SimulationController() = default;
    IShopSimulation* current_ = nullptr;
};
