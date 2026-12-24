#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "business_rules.h"
#include "i_shop_simulation.h"
#include "shop_memento.h"

class ShopFacade;

namespace logging { class LoggingProxy; }
class Warehouse;
class WarehouseManager;
class OrderManager;
class PaymentSystem;
class DeliveryService;
class ShopMediator;

// Нешаблонная общая часть симуляции. Она владеет отдельным экземпляром
// ShopFacade (со всеми подсистемами лаб. 1-5) и реализует пошаговый цикл,
// общий для одного и двух операторов. Шаблон ShopSystem добавляет Singleton
// и специализацию по числу операторов.
class ShopSimulationCore : public IShopSimulation {
private:
    BusinessRules* rules_ = nullptr;
    int operatorCount_ = 1;
    std::shared_ptr<logging::LoggingProxy> logger_;

    std::shared_ptr<Warehouse> mainWarehouse_;
    std::shared_ptr<Warehouse> reserveWarehouse_;
    std::shared_ptr<Warehouse> pickupWarehouse_;
    std::unique_ptr<WarehouseManager> warehouseManager_;
    std::unique_ptr<OrderManager> orderManager_;
    std::unique_ptr<PaymentSystem> paymentSystem_;
    std::unique_ptr<DeliveryService> deliveryService_;
    std::unique_ptr<ShopMediator> mediator_;
    std::unique_ptr<ShopFacade> facade_;

    bool initialized_ = false;
    bool gameActive_ = false;
    int currentOperator_ = 0;
    int turn_ = 0;
    int actionsLeft_ = 0;
    int ordersThisTurn_ = 0;
    double budget_ = 0.0;
    double peakTurnover_ = 0.0;
    std::vector<double> scores_;
    std::map<int, int> orderOwners_; // номер заказа -> индекс оператора
    int activeOrderId_ = 0;
    std::string lastMessage_;

    std::string buildAutoAction();
    void updateTurnoverPeak();

public:
    explicit ShopSimulationCore(int operatorCount);
    ~ShopSimulationCore() override;

    void setRules(BusinessRules& rules);

    void run() override;
    bool nextTurn() override;
    OperationResult processAction(const std::string& action) override;
    bool isVictory() const override;
    bool isDefeat() const override;

    bool initialize() override;
    OperationResult endSimulation() override;

    int getCurrentOperator() const override;
    int getOperatorCount() const override;
    int getTurn() const override;
    bool isActive() const override;

    ShopFacade& getFacade() override;
    const ShopFacade& getFacade() const override;

    // Интеграция с подсистемой сохранения лаб. 5.
    ShopMemento createMemento();
    void restore(const ShopMemento& memento);

    double getBudget() const override;
    void setBudget(double budget) override;
    void spendBudget(double amount) override;
    double getTurnover() const override;
    double getPeakTurnover() const override;
    int getCompletedOrders() const override;

    std::vector<double> getScores() const override;
    double getScore(int operatorIndex) const override;
    std::string getLastMessage() const override;
};
