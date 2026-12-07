#include "payment_system.h"
#include <cmath>
#include <stdexcept>

PaymentSystem::PaymentSystem(double initial_balance, const std::string& default_region)
    : initial_balance_(initial_balance), default_region_(default_region), next_customer_number_(1) {
}

std::shared_ptr<Customer> PaymentSystem::get_or_open_account(const std::string& full_name) {
    auto it = accounts_.find(full_name);
    if (it != accounts_.end()) return it->second;

    // Имя делим на имя и фамилию по первому пробелу ("Иван Петров")
    std::string first_name = full_name;
    std::string last_name;
    size_t space = full_name.find(' ');
    if (space != std::string::npos) {
        first_name = full_name.substr(0, space);
        last_name = full_name.substr(space + 1);
    }
    // Номер клиента занимаем только после того, как счёт успешно создан и пополнен
    auto customer = std::make_shared<Customer>("CUST-" + std::to_string(next_customer_number_), first_name, last_name, default_region_);
    customer->add_funds(initial_balance_);
    accounts_[full_name] = customer;
    ++next_customer_number_;
    return customer;
}

OperationResult PaymentSystem::process_payment(const std::shared_ptr<Customer>& customer, double amount) {
    if (!customer) return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, "Не указан клиент");
    if (amount < 0) return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, "Сумма платежа не может быть отрицательной");
    // Предусловие проверяем до списания
    if (customer->get_wallet_balance() < amount) {
        return OperationResult::failure(OperationStatus::FAILED_INSUFFICIENT_FUNDS,
            "Недостаточно средств у клиента " + customer->get_full_name() + ": нужно " +
            std::to_string(std::llround(amount)) + " руб., на счёте " + std::to_string(std::llround(customer->get_wallet_balance())) + " руб.");
    }
    customer->deduct_funds(amount);
    return OperationResult::success("Списано " + std::to_string(std::llround(amount)) + " руб. (остаток " +
        std::to_string(std::llround(customer->get_wallet_balance())) + " руб.)");
}

OperationResult PaymentSystem::refund(const std::shared_ptr<Customer>& customer, double amount) {
    if (!customer) return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, "Не указан клиент");
    if (amount < 0) return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS, "Сумма возврата не может быть отрицательной");
    customer->add_funds(amount);
    return OperationResult::success("Возвращено " + std::to_string(std::llround(amount)) + " руб. (остаток " +
        std::to_string(std::llround(customer->get_wallet_balance())) + " руб.)");
}

double PaymentSystem::check_balance(const std::shared_ptr<Customer>& customer) const {
    return customer ? customer->get_wallet_balance() : 0.0;
}

std::vector<CustomerData> PaymentSystem::snapshot_customers() const {
    std::vector<CustomerData> result;
    result.reserve(accounts_.size());
    for (const auto& pair : accounts_) {
        const auto& customer = pair.second;
        CustomerData data;
        data.id = customer->get_id();
        data.fullName = customer->get_full_name();
        data.region = customer->get_region();
        data.walletBalance = customer->get_wallet_balance();
        data.bonusPoints = customer->get_bonus_points();
        result.push_back(std::move(data));
    }
    return result;
}

int PaymentSystem::get_next_customer_number() const {
    return next_customer_number_;
}

void PaymentSystem::replace_accounts(std::map<std::string, std::shared_ptr<Customer>> accounts,
    int next_customer_number) {
    accounts_ = std::move(accounts);
    next_customer_number_ = next_customer_number > 0 ? next_customer_number : 1;
}

void PaymentSystem::set_default_region(const std::string& region) {
    if (region.empty()) throw std::invalid_argument("Регион по умолчанию не может быть пустым");
    default_region_ = region;
}

std::string PaymentSystem::get_default_region() const {
    return default_region_;
}
