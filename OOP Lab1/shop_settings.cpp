#include "shop_settings.h"
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include "delivery.h"

ShopSettings::ShopSettings() : data_{} {
}

const ShopSettingsData& ShopSettings::snapshot() const {
    return data_;
}

void ShopSettings::restore(const ShopSettingsData& data) {
    if (data.maxActiveOrders <= 0) {
        throw std::invalid_argument("Настройки: лимит активных заказов должен быть больше 0");
    }
    if (data.warehouseLoadLimit < 0) {
        throw std::invalid_argument("Настройки: лимит нагрузки на склад не может быть отрицательным");
    }
    if (data.region.empty()) {
        throw std::invalid_argument("Настройки: регион не может быть пустым");
    }
    if (data.vatRate < 0.0 || data.vatRate > 100.0) {
        throw std::invalid_argument("Настройки: ставка НДС должна быть в диапазоне 0..100");
    }
    DeliveryType type;
    if (!delivery_type_from_string(data.defaultDeliveryType, type)) {
        throw std::invalid_argument("Настройки: неизвестный способ доставки по умолчанию '" +
            data.defaultDeliveryType + "'");
    }
    data_ = data;
}

int ShopSettings::get_max_active_orders() const { return data_.maxActiveOrders; }
int ShopSettings::get_warehouse_load_limit() const { return data_.warehouseLoadLimit; }
std::string ShopSettings::get_default_delivery_type() const { return data_.defaultDeliveryType; }
std::string ShopSettings::get_region() const { return data_.region; }
double ShopSettings::get_vat_rate() const { return data_.vatRate; }

std::string ShopSettings::describe() const {
    std::ostringstream out;
    out << "Настройки: max active orders=" << data_.maxActiveOrders
        << ", warehouse load limit=" << data_.warehouseLoadLimit
        << ", default delivery=" << data_.defaultDeliveryType
        << ", region=" << data_.region
        << ", VAT=" << std::fixed << std::setprecision(1) << data_.vatRate << "%";
    return out.str();
}
