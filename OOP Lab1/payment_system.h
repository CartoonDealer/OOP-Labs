#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "customer.h"
#include "shop_memento.h"
#include "types.h"

// Платёжная система. Деньги лежат в кошельках Customer из лаб. 1; PaymentSystem ведёт счета клиентов
// по имени (новый клиент получает стартовый баланс) и выполняет списание/возврат.
// О заказах, складе и посреднике ничего не знает.
class PaymentSystem {
private:
    std::map<std::string, std::shared_ptr<Customer>> accounts_;
    double initial_balance_;
    std::string default_region_;
    int next_customer_number_;

public:
    explicit PaymentSystem(double initial_balance = 1000000.0, const std::string& default_region = "СПб");

    // Возвращает счёт клиента, при первом обращении открывает его (идемпотентно)
    std::shared_ptr<Customer> get_or_open_account(const std::string& full_name);

    OperationResult process_payment(const std::shared_ptr<Customer>& customer, double amount);
    OperationResult refund(const std::shared_ptr<Customer>& customer, double amount);
    double check_balance(const std::shared_ptr<Customer>& customer) const;

    // ---- Снимок/восстановление (лаб. 5) ----
    std::vector<CustomerData> snapshot_customers() const;
    int get_next_customer_number() const;
    void replace_accounts(std::map<std::string, std::shared_ptr<Customer>> accounts,
        int next_customer_number);
    void set_default_region(const std::string& region);
    std::string get_default_region() const;
};
