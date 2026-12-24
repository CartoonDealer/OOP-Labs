#pragma once
#include <memory>
#include <stdexcept>
#include <string>
#include "shop_system_core.h"

// Шаблонный Singleton симуляции. Один экземпляр на специализацию
// ShopSystem<Rules, OperatorsCount>; для 2 операторов есть частичная
// специализация с дополнительной логикой подсчёта очков.
template <typename Rules, int OperatorsCount>
class ShopSystem : public ShopSimulationCore {
    static_assert(OperatorsCount == 1, "Для двух операторов используйте ShopSystem<Rules, 2>");

public:
    static ShopSystem& getInstance(const Rules& rules) {
        auto& instance = storage();
        if (!instance) {
            instance.reset(new ShopSystem(rules));
        }
        else if (instance->businessRules_.getConfigurationKey() != rules.getConfigurationKey()) {
            throw std::runtime_error(
                "ShopSystem уже настроен с другими правилами; вызовите resetInstance() для новой сессии");
        }
        return *instance;
    }

    static void resetInstance() { storage().reset(); }
    static bool hasInstance() { return static_cast<bool>(storage()); }

    const Rules& getRules() const { return businessRules_; }

    ShopSystem(const ShopSystem&) = delete;
    ShopSystem& operator=(const ShopSystem&) = delete;
    ShopSystem(ShopSystem&&) = delete;
    ShopSystem& operator=(ShopSystem&&) = delete;

private:
    explicit ShopSystem(const Rules& rules)
        : ShopSimulationCore(1), businessRules_(rules) {
        setRules(businessRules_);
    }

    // function-local static: безопасная инициализация и единая область сессии.
    static std::unique_ptr<ShopSystem>& storage() {
        static std::unique_ptr<ShopSystem> instance;
        return instance;
    }

    Rules businessRules_;
};

// Частичная специализация для двух операторов: поочерёдные ходы и
// раздельный учёт очков (в базовом ядре уже есть scores_ и смена оператора).
template <typename Rules>
class ShopSystem<Rules, 2> : public ShopSimulationCore {
public:
    static ShopSystem& getInstance(const Rules& rules) {
        auto& instance = storage();
        if (!instance) {
            instance.reset(new ShopSystem(rules));
        }
        else if (instance->businessRules_.getConfigurationKey() != rules.getConfigurationKey()) {
            throw std::runtime_error(
                "ShopSystem<Rules,2> уже настроен с другими правилами; вызовите resetInstance()");
        }
        return *instance;
    }

    static void resetInstance() { storage().reset(); }
    static bool hasInstance() { return static_cast<bool>(storage()); }

    const Rules& getRules() const { return businessRules_; }

    // 1 или 2 — номер лидера по очкам; -1 при равенстве.
    int getWinningOperator() const {
        if (getScore(0) == getScore(1)) return -1;
        return getScore(0) > getScore(1) ? 1 : 2;
    }

    ShopSystem(const ShopSystem&) = delete;
    ShopSystem& operator=(const ShopSystem&) = delete;
    ShopSystem(ShopSystem&&) = delete;
    ShopSystem& operator=(ShopSystem&&) = delete;

private:
    explicit ShopSystem(const Rules& rules)
        : ShopSimulationCore(2), businessRules_(rules) {
        setRules(businessRules_);
    }

    static std::unique_ptr<ShopSystem>& storage() {
        static std::unique_ptr<ShopSystem> instance;
        return instance;
    }

    Rules businessRules_;
};
