#pragma once
#include "business_rules.h"

// Оптовый режим: 4 товара крупными партиями (>=10 шт.), высокий бюджет,
// оптовые цены, медленная доставка; победа - оборот 500 000 руб.
// Количество товара в одном оптовом заказе - 10 шт. (партия от 10),
// что согласовано с формулировкой режима и с весом POST (10 кг).
class B2BRules : public BusinessRules {
private:
    double maxBudget_;
    int maxTurns_;

public:
    explicit B2BRules(double maxBudget = 1000000.0, int maxTurns = 40);

    void setup(IShopSimulation& system) override;
    bool checkVictory(const IShopSimulation& system) const override;
    bool checkDefeat(const IShopSimulation& system) const override;
    int getMaxOrdersPerTurn() const override;
    double getMaxBudget() const override;
    double getStartingBudget() const override;
    std::string getName() const override;
    std::string getConfigurationKey() const override;
    int getOrderQuantity() const override { return 10; }
    DeliveryType getPreferredDeliveryType() const override { return DeliveryType::POST; }
    int getMaxTurns() const override { return maxTurns_; }
};
