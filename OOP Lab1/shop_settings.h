#pragma once
#include <string>
#include "shop_memento.h"

// Настройки магазина из лаб. 5. Хранятся отдельно от менеджеров,
// чтобы их можно было целиком сохранить и восстановить.
class ShopSettings {
private:
    ShopSettingsData data_;

public:
    ShopSettings();

    const ShopSettingsData& snapshot() const;
    void restore(const ShopSettingsData& data);

    int get_max_active_orders() const;
    int get_warehouse_load_limit() const;
    std::string get_default_delivery_type() const;
    std::string get_region() const;
    double get_vat_rate() const;

    std::string describe() const;
};
