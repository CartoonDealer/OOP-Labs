#pragma once
#include <string>
#include <vector>
#include "types.h"

class ShopFacade;

// Общий интерфейс симуляции (лаб. 6). Реализуется шаблоном ShopSystem<Rules, OperatorsCount>.
class IShopSimulation {
public:
    virtual ~IShopSimulation() = default;

    virtual void run() = 0;
    virtual bool nextTurn() = 0;
    virtual OperationResult processAction(const std::string& action) = 0;
    virtual bool isVictory() const = 0;
    virtual bool isDefeat() const = 0;

    virtual bool initialize() = 0;
    virtual OperationResult endSimulation() = 0;

    virtual int getCurrentOperator() const = 0; // 0-based
    virtual int getOperatorCount() const = 0;
    virtual int getTurn() const = 0;
    virtual bool isActive() const = 0;

    virtual ShopFacade& getFacade() = 0;
    virtual const ShopFacade& getFacade() const = 0;

    virtual double getBudget() const = 0;
    virtual void setBudget(double budget) = 0;
    virtual void spendBudget(double amount) = 0;
    virtual double getTurnover() const = 0;
    virtual double getPeakTurnover() const = 0;
    virtual int getCompletedOrders() const = 0;

    virtual std::vector<double> getScores() const = 0;
    virtual double getScore(int operatorIndex) const = 0;
    virtual std::string getLastMessage() const = 0;
};
