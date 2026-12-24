#include "b2b_rules.h"
#include <sstream>
#include <stdexcept>
#include "i_shop_simulation.h"
#include "shop_facade.h"

namespace {

struct ProductSpec {
    const char* type;
    const char* name;
    int price;
    int quantity;
};

} // namespace

B2BRules::B2BRules(double maxBudget, int maxTurns)
    : maxBudget_(maxBudget), maxTurns_(maxTurns) {
    if (maxBudget_ < 0.0) throw std::invalid_argument("B2B: бюджет не может быть отрицательным");
    if (maxTurns_ <= 0) throw std::invalid_argument("B2B: лимит ходов должен быть больше 0");
}

void B2BRules::setup(IShopSimulation& system) {
    // Бюджет и параметры хода берутся из полей/геттеров правил.
    // Массив ниже — данные стартовой конфигурации B2B: 4 товара,
    // крупные складские партии 50/40/30/20 (>=10), оптовые цены.
    system.setBudget(getStartingBudget());
    const ProductSpec products[] = {
        { "Other", "Оптовая коробка A", 12000, 50 },
        { "Other", "Оптовая коробка B", 9000, 40 },
        { "Other", "Паллета", 15000, 30 },
        { "Other", "Рулон упаковки", 7000, 20 }
    };
    for (const auto& item : products) {
        OperationResult result = system.getFacade().add_product(
            item.type, item.name, item.price, item.quantity);
        if (!result.is_success()) {
            throw std::runtime_error("B2B setup: " + result.message);
        }
    }
}

bool B2BRules::checkVictory(const IShopSimulation& system) const {
    return system.getTurnover() >= 500000.0;
}

bool B2BRules::checkDefeat(const IShopSimulation& system) const {
    if (system.getTurn() > maxTurns_) return true;
    const double peak = system.getPeakTurnover();
    if (peak > 0.0 && system.getTurnover() < peak * 0.5) return true;
    return !system.getFacade().has_available_stock();
}

int B2BRules::getMaxOrdersPerTurn() const { return 2; }
double B2BRules::getMaxBudget() const { return maxBudget_; }
double B2BRules::getStartingBudget() const { return maxBudget_; }
std::string B2BRules::getName() const { return "B2B"; }

std::string B2BRules::getConfigurationKey() const {
    std::ostringstream out;
    out << "B2B|" << maxBudget_ << "|" << maxTurns_;
    return out.str();
}
