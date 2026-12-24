#pragma once
#include "business_rules.h"

// Розничный режим: широкий ассортимент (12 товаров), малые партии 1-3 шт.,
// ограниченный бюджет; победа - 20 обработанных (доставленных) заказов.
class B2CRules : public BusinessRules {
private:
    double maxBudget_;
    int maxTurns_;

public:
    explicit B2CRules(double maxBudget = 100000.0, int maxTurns = 80);

    void setup(IShopSimulation& system) override;
    bool checkVictory(const IShopSimulation& system) const override;
    bool checkDefeat(const IShopSimulation& system) const override;
    int getMaxOrdersPerTurn() const override;
    double getMaxBudget() const override;
    double getStartingBudget() const override;
    std::string getName() const override;
    std::string getConfigurationKey() const override;
    int getOrderQuantity() const override { return 1; }
    DeliveryType getPreferredDeliveryType() const override { return DeliveryType::PICKUP; }
    int getMaxTurns() const override { return maxTurns_; }
};
