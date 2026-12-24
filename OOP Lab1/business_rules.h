#pragma once
#include <string>
#include "delivery.h"

class IShopSimulation;

// Бизнес-правила режима магазина (лаб. 6).
// Методы принимают интерфейс IShopSimulation, который реализует
// шаблонный ShopSystem<Rules, OperatorsCount>.
class BusinessRules {
public:
    virtual ~BusinessRules() = default;

    virtual void setup(IShopSimulation& system) = 0;
    virtual bool checkVictory(const IShopSimulation& system) const = 0;
    virtual bool checkDefeat(const IShopSimulation& system) const = 0;
    virtual int getMaxOrdersPerTurn() const = 0;
    virtual double getMaxBudget() const = 0;
    virtual double getStartingBudget() const = 0;
    virtual std::string getName() const = 0;
    virtual std::string getConfigurationKey() const { return getName(); }

    // Дополнительные параметры, которые влияют на ход симуляции.
    virtual int getOrderQuantity() const { return 1; }
    virtual DeliveryType getPreferredDeliveryType() const { return DeliveryType::PICKUP; }
    virtual int getMaxTurns() const { return 100; }
};
