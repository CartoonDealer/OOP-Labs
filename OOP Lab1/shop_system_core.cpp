#include "shop_system_core.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <stdexcept>
#include "delivery_service.h"
#include "file_logger.h"
#include "log_proxy.h"
#include "order.h"
#include "order_manager.h"
#include "payment_system.h"
#include "shop_facade.h"
#include "shop_mediator.h"
#include "text_formatter.h"
#include "tokenizer.h"
#include "warehouse.h"
#include "warehouse_manager.h"

ShopSimulationCore::ShopSimulationCore(int operatorCount)
    : operatorCount_(operatorCount) {
    if (operatorCount_ < 1) {
        throw std::invalid_argument("ShopSimulationCore: нужно хотя бы одного оператора");
    }

    logger_ = std::make_shared<logging::LoggingProxy>(
        std::make_unique<logging::FileLogger>("simulation.log"),
        std::make_unique<logging::TextFormatter>());

    mainWarehouse_ = std::make_shared<Warehouse>("Главный склад", 100);
    reserveWarehouse_ = std::make_shared<Warehouse>("Резервный склад", 100);
    pickupWarehouse_ = std::make_shared<Warehouse>("ПВЗ", 100);

    warehouseManager_ = std::make_unique<WarehouseManager>(
        std::vector<std::shared_ptr<Warehouse>>{ mainWarehouse_, reserveWarehouse_, pickupWarehouse_ },
        logger_);
    orderManager_ = std::make_unique<OrderManager>(15, logger_);
    orderManager_->set_warehouses({ mainWarehouse_, reserveWarehouse_ }, { pickupWarehouse_ });
    paymentSystem_ = std::make_unique<PaymentSystem>();
    deliveryService_ = std::make_unique<DeliveryService>();
    mediator_ = std::make_unique<ShopMediator>(*warehouseManager_, *orderManager_,
        *paymentSystem_, *deliveryService_, logger_);
    facade_ = std::make_unique<ShopFacade>(*warehouseManager_, *mediator_, logger_, true);
}

ShopSimulationCore::~ShopSimulationCore() = default;

void ShopSimulationCore::setRules(BusinessRules& rules) {
    rules_ = &rules;
}

void ShopSimulationCore::updateTurnoverPeak() {
    peakTurnover_ = std::max(peakTurnover_, facade_->get_turnover());
}

bool ShopSimulationCore::initialize() {
    if (!rules_) {
        lastMessage_ = "Не заданы бизнес-правила";
        return false;
    }
    if (initialized_) {
        lastMessage_ = "Сессия уже инициализирована; для новой сессии вызовите resetInstance()";
        return false;
    }

    initialized_ = true;
    gameActive_ = true;
    currentOperator_ = 0;
    turn_ = 1;
    actionsLeft_ = rules_->getMaxOrdersPerTurn() * 5;
    ordersThisTurn_ = 0;
    budget_ = rules_->getStartingBudget();
    peakTurnover_ = 0.0;
    scores_.assign(static_cast<size_t>(operatorCount_), 0.0);
    orderOwners_.clear();
    activeOrderId_ = 0;

    try {
        rules_->setup(*this);
    }
    catch (const std::exception& error) {
        lastMessage_ = std::string("Ошибка настройки правил: ") + error.what();
        gameActive_ = false;
        return false;
    }

    updateTurnoverPeak();
    if (isVictory() || isDefeat()) {
        gameActive_ = false;
        lastMessage_ = "Симуляция завершилась сразу после настройки";
    }
    else {
        lastMessage_ = "Симуляция запущена";
    }
    return true;
}

bool ShopSimulationCore::isVictory() const {
    return rules_ && rules_->checkVictory(*this);
}

bool ShopSimulationCore::isDefeat() const {
    return rules_ && rules_->checkDefeat(*this);
}

std::string ShopSimulationCore::buildAutoAction() {
    // Сначала доводим текущий заказ до Delivered, затем создаём следующий.
    if (activeOrderId_ != 0) {
        auto order = facade_->find_order(activeOrderId_);
        if (!order) {
            activeOrderId_ = 0;
        }
        else if (order->get_status() == OrderStatus::PENDING &&
            order->get_payment_status() == PaymentStatus::UNPAID) {
            return "confirm payment " + std::to_string(activeOrderId_);
        }
        else if (order->get_status() == OrderStatus::PENDING &&
            order->get_payment_status() == PaymentStatus::PAID) {
            return "pack order " + std::to_string(activeOrderId_);
        }
        else if (order->get_status() == OrderStatus::PACKED) {
            return "ship order " + std::to_string(activeOrderId_);
        }
        else if (order->get_status() == OrderStatus::SHIPPED) {
            return "deliver order " + std::to_string(activeOrderId_);
        }
        else {
            activeOrderId_ = 0;
        }
    }

    if (ordersThisTurn_ >= rules_->getMaxOrdersPerTurn()) return "";

    const int preferred = std::max(1, rules_->getOrderQuantity());
    for (int productId : facade_->get_available_product_ids()) {
        const int stock = facade_->get_stock_quantity(productId);
        if (stock <= 0) continue;
        const int quantity = std::min(preferred, stock);
        if (quantity <= 0) continue;

        std::ostringstream action;
        action << "create order \"Оператор " << (currentOperator_ + 1) << "\" "
            << productId << ":" << quantity << " "
            << delivery_type_to_string(rules_->getPreferredDeliveryType());
        return action.str();
    }
    return "";
}

OperationResult ShopSimulationCore::processAction(const std::string& action) {
    if (!initialized_ || !gameActive_) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_STATE,
            "Симуляция не запущена или уже завершена");
    }
    if (actionsLeft_ <= 0) {
        return OperationResult::failure(OperationStatus::FAILED_BLOCKED,
            "Лимит действий на ход исчерпан; выполните next_turn");
    }

    auto tokens = Tokenizer::tokenize(action);
    if (!tokens.has_value() || tokens->empty()) {
        return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS,
            "Некорректная команда симуляции");
    }
    if ((*tokens)[0] == "start_simulation" || (*tokens)[0] == "next_turn" ||
        (*tokens)[0] == "end_simulation") {
        return OperationResult::failure(OperationStatus::FAILED_BLOCKED,
            "Управляющие команды симуляции нельзя выполнять через processAction");
    }

    if ((*tokens)[0] == "create" && tokens->size() >= 2 && (*tokens)[1] == "order" &&
        ordersThisTurn_ >= rules_->getMaxOrdersPerTurn()) {
        return OperationResult::failure(OperationStatus::FAILED_BLOCKED,
            "Лимит заказов на ход исчерпан; выполните next_turn");
    }

    double productCost = 0.0;
    const bool isAddProduct = (*tokens)[0] == "add" && tokens->size() >= 2 && (*tokens)[1] == "product";
    if (isAddProduct) {
        if (tokens->size() < 6) {
            return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS,
                "add product: нужны type, name, price, quantity");
        }
        try {
            const int price = std::stoi((*tokens)[4]);
            const int quantity = std::stoi((*tokens)[5]);
            productCost = static_cast<double>(price) * quantity;
        }
        catch (const std::exception&) {
            return OperationResult::failure(OperationStatus::FAILED_INVALID_ARGUMENTS,
                "add product: цена и количество должны быть числами");
        }
        if (productCost > budget_) {
            return OperationResult::failure(OperationStatus::FAILED_INSUFFICIENT_FUNDS,
                "Недостаточно бюджета на закупку товара");
        }
    }

    OperationResult result = facade_->process_input(action);
    if (!result.is_success()) {
        lastMessage_ = result.message;
        return result;
    }

    --actionsLeft_;
    lastMessage_ = result.message;

    if ((*tokens)[0] == "create" && tokens->size() >= 2 && (*tokens)[1] == "order") {
        ++ordersThisTurn_;
        if (result.entity_id > 0) {
            activeOrderId_ = result.entity_id;
            orderOwners_[result.entity_id] = currentOperator_;
        }
    }
    else if ((*tokens)[0] == "add" && tokens->size() >= 2 && (*tokens)[1] == "product") {
        spendBudget(productCost);
    }
    else if ((*tokens)[0] == "deliver" && tokens->size() >= 3) {
        try {
            const int orderId = std::stoi((*tokens)[2]);
            auto owner = orderOwners_.find(orderId);
            if (owner != orderOwners_.end() && owner->second >= 0 &&
                owner->second < static_cast<int>(scores_.size())) {
                scores_[owner->second] += 1.0;
                orderOwners_.erase(owner);
            }
            if (activeOrderId_ == orderId) activeOrderId_ = 0;
        }
        catch (const std::exception&) {
        }
    }
    else if ((*tokens)[0] == "cancel" && tokens->size() >= 3) {
        try {
            const int orderId = std::stoi((*tokens)[2]);
            orderOwners_.erase(orderId);
            if (activeOrderId_ == orderId) activeOrderId_ = 0;
        }
        catch (const std::exception&) {
        }
    }

    updateTurnoverPeak();
    if (isVictory() || isDefeat()) {
        gameActive_ = false;
        lastMessage_ += isVictory() ? "\nСимуляция завершена: победа." : "\nСимуляция завершена: поражение.";
    }
    return result;
}

bool ShopSimulationCore::nextTurn() {
    if (!gameActive_) return false;
    if (isVictory() || isDefeat()) {
        gameActive_ = false;
        return false;
    }

    currentOperator_ = (currentOperator_ + 1) % operatorCount_;
    ++turn_;
    actionsLeft_ = rules_->getMaxOrdersPerTurn() * 5;
    ordersThisTurn_ = 0;

    if (isVictory() || isDefeat()) {
        gameActive_ = false;
        return false;
    }
    return true;
}

void ShopSimulationCore::run() {
    if (!initialized_) {
        if (!initialize()) return;
    }
    if (!gameActive_) return;

    for (int guard = 0; guard < 20000 && gameActive_; ++guard) {
        if (isVictory() || isDefeat()) {
            gameActive_ = false;
            break;
        }
        if (actionsLeft_ <= 0) {
            if (!nextTurn()) break;
            continue;
        }

        const std::string action = buildAutoAction();
        if (action.empty()) {
            if (ordersThisTurn_ >= rules_->getMaxOrdersPerTurn()) {
                if (!nextTurn()) break;
                continue;
            }
            lastMessage_ = "Нет доступных действий: товары закончились";
            gameActive_ = false;
            break;
        }

        OperationResult result = processAction(action);
        if (result.is_success()) continue;

        // Неудачная попытка не должна зацикливать симуляцию.
        if (activeOrderId_ != 0) activeOrderId_ = 0;
        if (actionsLeft_ <= 0 || ordersThisTurn_ >= rules_->getMaxOrdersPerTurn()) {
            if (!nextTurn()) break;
        }
    }

    if (isVictory() || isDefeat()) {
        gameActive_ = false;
        lastMessage_ = isVictory() ? "Симуляция завершена: победа." : "Симуляция завершена: поражение.";
    }
}

OperationResult ShopSimulationCore::endSimulation() {
    gameActive_ = false;
    const std::string outcome = isVictory() ? "ПОБЕДА" : (isDefeat() ? "ПОРАЖЕНИЕ" : "ОСТАНОВЛЕНА");
    std::ostringstream out;
    out << "Симуляция " << (rules_ ? rules_->getName() : "?") << ": " << outcome
        << ", ходов=" << turn_
        << ", операторов=" << operatorCount_
        << ", завершено заказов=" << getCompletedOrders()
        << ", оборот=" << getTurnover()
        << ", бюджет=" << budget_;
    for (int i = 0; i < operatorCount_; ++i) {
        out << ", очки оператора " << (i + 1) << "=" << getScore(i);
    }
    lastMessage_ = out.str();
    return OperationResult::success(lastMessage_);
}

int ShopSimulationCore::getCurrentOperator() const { return currentOperator_; }
int ShopSimulationCore::getOperatorCount() const { return operatorCount_; }
int ShopSimulationCore::getTurn() const { return turn_; }
bool ShopSimulationCore::isActive() const { return gameActive_; }

ShopFacade& ShopSimulationCore::getFacade() { return *facade_; }
const ShopFacade& ShopSimulationCore::getFacade() const { return *facade_; }

ShopMemento ShopSimulationCore::createMemento() {
    return facade_->createMemento();
}

void ShopSimulationCore::restore(const ShopMemento& memento) {
    facade_->restore(memento);
}

double ShopSimulationCore::getBudget() const { return budget_; }

void ShopSimulationCore::setBudget(double budget) {
    budget_ = std::max(0.0, budget);
}

void ShopSimulationCore::spendBudget(double amount) {
    if (amount <= 0.0) return;
    budget_ = std::max(0.0, budget_ - amount);
}

double ShopSimulationCore::getTurnover() const { return facade_->get_turnover(); }
double ShopSimulationCore::getPeakTurnover() const { return peakTurnover_; }
int ShopSimulationCore::getCompletedOrders() const { return facade_->get_completed_orders_count(); }

std::vector<double> ShopSimulationCore::getScores() const { return scores_; }

double ShopSimulationCore::getScore(int operatorIndex) const {
    if (operatorIndex < 0 || operatorIndex >= static_cast<int>(scores_.size())) return 0.0;
    return scores_[operatorIndex];
}

std::string ShopSimulationCore::getLastMessage() const { return lastMessage_; }
