#include "discount_registry.h"
#include <algorithm>
#include <sstream>
#include <stdexcept>
#include "cashback_discount.h"
#include "date.h"
#include "free_delivery_discount.h"
#include "order.h"
#include "percent_discount.h"
#include "time_utils.h"

namespace {

std::string normalize_type(const std::string& type) {
    if (type == "percent" || type == "cashback" || type == "free_delivery") return type;
    return "";
}

std::string value_to_string(const DiscountData& data) {
    if (data.type == "percent") return "percent " + std::to_string(data.percent) + "%";
    if (data.type == "cashback") return "cashback " + std::to_string(data.cashbackRate) + "%";
    if (data.type == "free_delivery") return "free_delivery";
    return data.type;
}

} // namespace

void DiscountRegistry::clear() {
    discounts_.clear();
}

void DiscountRegistry::validate(const DiscountData& data) {
    if (normalize_type(data.type).empty()) {
        throw std::invalid_argument("Неизвестный тип скидки '" + data.type +
            "' (доступны: percent, cashback, free_delivery)");
    }
    if (data.type == "percent" && (data.percent < 1 || data.percent > 100)) {
        throw std::invalid_argument("Процент скидки должен быть в диапазоне 1..100");
    }
    if (data.type == "cashback" && (data.cashbackRate < 1 || data.cashbackRate > 100)) {
        throw std::invalid_argument("Ставка cashback должна быть в диапазоне 1..100");
    }
    if (!data.validUntil.empty()) {
        // Проверяем, что дата вообще корректна; просроченные скидки просто не применяются.
        try {
            Date parsed(data.validUntil);
            (void)parsed;
        }
        catch (const std::exception&) {
            throw std::invalid_argument("Скидка: некорректная дата действия '" + data.validUntil + "'");
        }
    }
}

void DiscountRegistry::activate(const DiscountData& data) {
    validate(data);
    discounts_.erase(std::remove_if(discounts_.begin(), discounts_.end(),
        [&](const DiscountData& existing) { return existing.type == data.type; }),
        discounts_.end());
    DiscountData stored = data;
    stored.isActive = true;
    discounts_.push_back(stored);
}

void DiscountRegistry::restore(const std::vector<DiscountData>& discounts) {
    std::vector<DiscountData> validated;
    validated.reserve(discounts.size());
    for (const auto& data : discounts) {
        validate(data);
        validated.push_back(data);
    }
    discounts_ = std::move(validated);
}

const std::vector<DiscountData>& DiscountRegistry::all() const {
    return discounts_;
}

std::vector<DiscountData> DiscountRegistry::active() const {
    std::vector<DiscountData> result;
    for (const auto& data : discounts_) {
        if (!data.isActive) continue;
        if (!data.validUntil.empty()) {
            try {
                if (Date(data.validUntil) < TimeUtils::get_today()) continue;
            }
            catch (const std::exception&) {
                continue;
            }
        }
        result.push_back(data);
    }
    return result;
}

void DiscountRegistry::apply_to(Order& order) const {
    for (const auto& data : active()) {
        if (data.type == "percent") {
            PercentDiscount discount(data.percent);
            discount.apply(order);
            order.add_applied_discount(value_to_string(data));
        }
        else if (data.type == "cashback") {
            CashbackDiscount discount(data.cashbackRate);
            discount.apply(order);
            order.add_applied_discount(value_to_string(data));
        }
        else if (data.type == "free_delivery") {
            FreeDeliveryDiscount discount;
            discount.apply(order);
            order.add_applied_discount(value_to_string(data));
        }
    }
}

std::string DiscountRegistry::describe() const {
    const auto active_discounts = active();
    if (active_discounts.empty()) return "Активные скидки: нет";
    std::ostringstream out;
    out << "Активные скидки:";
    for (const auto& data : active_discounts) {
        out << " " << value_to_string(data) << ";";
    }
    return out.str();
}
