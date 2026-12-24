#include "b2c_rules.h"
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

B2CRules::B2CRules(double maxBudget, int maxTurns)
    : maxBudget_(maxBudget), maxTurns_(maxTurns) {
    if (maxBudget_ < 0.0) throw std::invalid_argument("B2C: бюджет не может быть отрицательным");
    if (maxTurns_ <= 0) throw std::invalid_argument("B2C: лимит ходов должен быть больше 0");
}

void B2CRules::setup(IShopSimulation& system) {
    // Бюджет берётся из геттера правил; массив — стартовая конфигурация B2C:
    // 12 товаров, малые партии 1-3 шт.
    system.setBudget(getStartingBudget());
    const ProductSpec products[] = {
        { "Smartphone", "Смартфон Aurora", 15000, 3 },
        { "Smartphone", "Смартфон Nova", 12000, 2 },
        { "Laptop", "Ноутбук Office", 45000, 2 },
        { "Laptop", "Ноутбук Pro", 60000, 1 },
        { "Tablet", "Планшет Air", 20000, 3 },
        { "Headphones", "Наушники Bass", 5000, 2 },
        { "Other", "Чехол", 1000, 3 },
        { "Other", "Кабель", 800, 2 },
        { "Food", "Кофе", 700, 3 },
        { "Food", "Чай", 500, 2 },
        { "Chemical", "Средство для дома", 1200, 3 },
        { "Smartphone", "Смартфон Mini", 9000, 2 }
    };
    for (const auto& item : products) {
        OperationResult result = system.getFacade().add_product(
            item.type, item.name, item.price, item.quantity);
        if (!result.is_success()) {
            throw std::runtime_error("B2C setup: " + result.message);
        }
    }
}

bool B2CRules::checkVictory(const IShopSimulation& system) const {
    return system.getFacade().get_completed_orders_count() >= 20;
}

bool B2CRules::checkDefeat(const IShopSimulation& system) const {
    return system.getBudget() <= 0.0 || !system.getFacade().has_available_stock();
}

int B2CRules::getMaxOrdersPerTurn() const { return 3; }
double B2CRules::getMaxBudget() const { return maxBudget_; }
double B2CRules::getStartingBudget() const { return maxBudget_; }
std::string B2CRules::getName() const { return "B2C"; }

std::string B2CRules::getConfigurationKey() const {
    std::ostringstream out;
    out << "B2C|" << maxBudget_ << "|" << maxTurns_;
    return out.str();
}
