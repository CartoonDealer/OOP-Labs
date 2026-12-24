// Простые тесты без внешних библиотек: парсинг, история команд, посредник (в т.ч. откаты), фасад,
// подсистема логирования из лаб. 4, снимок/сохранение/загрузка из лаб. 5.
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>
#include <type_traits>
#include "compensation_log.h"
#include "console_logger.h"
#include "csv_formatter.h"
#include "b2b_rules.h"
#include "b2c_rules.h"
#include "file_logger.h"
#include "file_validator.h"
#include "food_product.h"
#include "delivery_service.h"
#include "json_formatter.h"
#include "log_formatter_factory.h"
#include "log_proxy.h"
#include "logger_factory.h"
#include "null_logger.h"
#include "order_manager.h"
#include "payment_system.h"
#include "shop_facade.h"
#include "shop_loader.h"
#include "shop_mediator.h"
#include "shop_serializer.h"
#include "shop_settings.h"
#include "shop_system.h"
#include "simulation_controller.h"
#include "text_formatter.h"
#include "tokenizer.h"
#include "warehouse.h"
#include "warehouse_manager.h"

static int failed = 0;
static int passed = 0;

static void check(bool condition, const std::string& name) {
    if (condition) { ++passed; std::cout << "[ OK ] " << name << "\n"; }
    else { ++failed; std::cout << "[FAIL] " << name << "\n"; }
}

// Полная сборка магазина с заданной вместимостью складов (в ячейках)
#define SETUP_SHOP_CAP(CAP) \
    auto wh_main = std::make_shared<Warehouse>("main", CAP); auto wh_reserve = std::make_shared<Warehouse>("reserve", CAP); \
    auto wh_pvz = std::make_shared<Warehouse>("pvz", CAP); \
    WarehouseManager warehouse_manager({ wh_main, wh_reserve, wh_pvz }); OrderManager order_manager; \
    order_manager.set_warehouses({ wh_main, wh_reserve }, { wh_pvz }); \
    PaymentSystem payment_system; DeliveryService delivery_service; \
    ShopMediator mediator(warehouse_manager, order_manager, payment_system, delivery_service); \
    ShopFacade facade(warehouse_manager, mediator);
#define SETUP_SHOP SETUP_SHOP_CAP(100)

static void test_tokenizer() {
    auto tokens = Tokenizer::tokenize("create order \"Иван Петров\" 1,2 courier");
    check(tokens.has_value() && tokens->size() == 5 && (*tokens)[2] == "Иван Петров", "парсинг: кавычки объединяют слова");
    check(!Tokenizer::tokenize("add product \"oops").has_value(), "парсинг: незакрытая кавычка -> ошибка");
}

static void test_chain() {
    SETUP_SHOP
    check(facade.process_input("blah blah").status == OperationStatus::FAILED_UNKNOWN_COMMAND, "цепочка: неизвестная команда");
    check(facade.process_input("add product Laptop X abc 5").status == OperationStatus::FAILED_INVALID_ARGUMENTS, "цепочка: нечисловая цена");
    check(facade.process_input("add product Toaster X 5 5").status == OperationStatus::FAILED_INVALID_ARGUMENTS, "цепочка: неизвестный тип товара");
    check(facade.process_input("help").is_success(), "цепочка: help");
    check(facade.process_input("add product Smartphone \"iPhone 15\" 100000 5").is_success(), "цепочка: add product");
    check(facade.process_input("change quantity 1 -2").is_success(), "цепочка: отрицательная дельта");
    check(facade.process_input("change quantity 1 -100").status == OperationStatus::FAILED_INSUFFICIENT_STOCK, "склад: остаток не может уйти в минус");
    check(facade.process_input("move product 1 to 2").is_success() && warehouse_manager.find_warehouse_id(1) == 2, "цепочка: move product между складами");
    check(facade.process_input("move product 1 to 9").status == OperationStatus::FAILED_INVALID_ARGUMENTS, "цепочка: нет такого склада");
    check(facade.process_input("show products").is_success(), "цепочка: show products");
}

static void test_ids_and_factory() {
    SETUP_SHOP_CAP(1)
    check(facade.process_input("add product Laptop A 10 1").is_success(), "id: первый товар получил id 1");
    check(facade.process_input("add product Laptop B 10 1").status == OperationStatus::FAILED_UNAVAILABLE, "id: нет места на складе -> ошибка");
    check(facade.process_input("add product Food C 10 1").is_success(), "id: отказ не сжёг номер, но товар в другой зоне размещён");
    check(warehouse_manager.find_by_id(2) != nullptr && warehouse_manager.find_by_id(2)->get_category() == "Food", "id: следующий товар получил id 2 (без пропусков)");
    check(dynamic_cast<FoodProduct*>(warehouse_manager.find_by_id(2).get()) != nullptr, "фабрика: Food создаёт FoodProduct из лаб. 1");
}

static void test_history() {
    SETUP_SHOP
    facade.process_input("add product Laptop \"MacBook Pro\" 200000 3");
    facade.process_input("change price 1 150000");
    check(facade.get_history_size() == 2, "история: две команды сохранены");
    check(facade.undo_last().is_success() && warehouse_manager.find_by_id(1)->get_price().get_value() == 200000, "история: undo возвращает цену");
    check(facade.undo_last().is_success() && warehouse_manager.find_by_id(1) == nullptr, "история: undo добавления удаляет товар");
    check(facade.undo_last().status == OperationStatus::FAILED_EMPTY_HISTORY, "история: undo при пустой истории");

    facade.process_input("add product Food Milk 90 10"); // id 2: номера не переиспользуются
    facade.process_input("move product 2 to 3");
    check(facade.undo_last().is_success() && warehouse_manager.find_warehouse_id(2) == 1, "история: undo перемещения");
    facade.process_input("remove product 2");
    check(warehouse_manager.find_by_id(2) == nullptr, "история: товар удалён");
    check(facade.undo_last().is_success() && warehouse_manager.find_by_id(2) != nullptr && warehouse_manager.get_stock_quantity(2) == 10, "история: undo удаления возвращает товар с id и остатком");
    facade.process_input("show products");
    check(facade.get_history_size() == 1, "история: show-команды не сохраняются");
}

static void test_mediator_happy_path() {
    SETUP_SHOP
    facade.process_input("add product Smartphone \"iPhone 15\" 100000 5");
    facade.process_input("add product Laptop \"MacBook Pro\" 200000 3");

    check(facade.process_input("create order \"Иван\" 1,2 courier").is_success(), "посредник: заказ создан");
    check(warehouse_manager.get_stock_quantity(1) == 4 && warehouse_manager.get_stock_quantity(2) == 2, "посредник: товар зарезервирован на складе");
    check(order_manager.find_order(1)->get_total_price() == 300500, "посредник: итог = товары + доставка (стратегия из лаб. 2)");
    check(facade.process_input("remove product 1").status == OperationStatus::FAILED_RESERVED, "посредник: нельзя удалить зарезервированный товар");
    check(facade.process_input("ship order 1").status == OperationStatus::FAILED_INVALID_STATE, "посредник: нельзя отправить неоплаченный");
    check(facade.process_input("confirm payment 1").is_success(), "посредник: оплата");
    check(order_manager.find_order(1)->get_customer()->get_wallet_balance() == 1000000 - 300500, "оплата: списание с кошелька Customer");
    check(facade.process_input("confirm payment 1").status == OperationStatus::FAILED_INVALID_STATE, "посредник: повторная оплата запрещена");

    check(facade.process_input("cancel order 1").is_success(), "посредник: отмена оплаченного заказа");
    check(warehouse_manager.get_stock_quantity(1) == 5, "посредник: после отмены товар вернулся на склад");
    check(order_manager.find_order(1)->get_customer()->get_wallet_balance() == 1000000, "посредник: после отмены деньги возвращены");
    check(facade.process_input("remove product 1").is_success(), "посредник: после отмены удаление разрешено");

    facade.process_input("create order \"Ян\" 2 post");
    facade.process_input("confirm payment 2");
    check(facade.process_input("ship order 2").is_success(), "посредник: отправка оплаченного");
    check(facade.process_input("cancel order 2").status == OperationStatus::FAILED_BLOCKED, "посредник: отправленный не отменить");
    check(facade.process_input("remove product 2").is_success(), "посредник: после отправки товар уже не зарезервирован");
}

static void test_precondition_failures_change_nothing() {
    SETUP_SHOP
    facade.process_input("add product Laptop \"MacBook Pro\" 200000 3");
    check(facade.process_input("create order \"Ян\" 99 courier").status == OperationStatus::FAILED_NOT_FOUND, "предусловия: несуществующий товар");
    check(facade.process_input("create order \"Ян\" 1:50 post").status == OperationStatus::FAILED_INSUFFICIENT_STOCK, "предусловия: не хватает на складе");
    check(warehouse_manager.get_stock_quantity(1) == 3, "предусловия: резерва не осталось");
    check(order_manager.get_orders().empty(), "предусловия: заказ не создан");

    facade.process_input("add product Other Rock 1 100"); // id 2
    check(facade.process_input("create order \"Ян\" 2:16 pickup").status == OperationStatus::FAILED_BLOCKED, "предусловия: лимит 15 товаров из лаб. 2");
    check(warehouse_manager.get_stock_quantity(2) == 100, "предусловия: лимит проверен до резерва");

    facade.process_input("add product Laptop Dell 100 50"); // id 3, вес 2.5 кг
    check(facade.process_input("create order \"Ян\" 3:9 post").status == OperationStatus::FAILED_UNAVAILABLE, "предусловия: почта не берёт > 10 кг");
    check(warehouse_manager.get_stock_quantity(3) == 50, "предусловия: недоступная доставка не оставляет резерва");
}

static void test_rollback_on_placement_failure() {
    // На складе №1 всего 2 ячейки: оба товара занимают их, позиции заказа в зоне SHELF разместить некуда
    SETUP_SHOP_CAP(2)
    facade.process_input("add product Laptop A 100 5");
    facade.process_input("add product Laptop B 100 5");
    OperationResult result = facade.process_input("create order \"Ян\" 1,2 courier");
    check(!result.is_success(), "откат: размещение позиций не удалось");
    check(warehouse_manager.get_stock_quantity(1) == 5 && warehouse_manager.get_stock_quantity(2) == 5, "откат: остатки вернулись");
    check(order_manager.get_orders().empty(), "откат: заказ удалён");
    check(result.message.find("Выполненные шаги отменены") != std::string::npos, "откат: пользователь видит, что шаги отменены");
    auto probe_customer = std::make_shared<Customer>("c", "a", "b", "СПб");
    check(delivery_service.is_available(DeliveryType::COURIER, Order("X", probe_customer)), "откат: места доставки не заняты");
    facade.process_input("remove product 2");
    check(facade.process_input("create order \"Ян\" 1 courier").is_success(), "откат: после освобождения места заказ создаётся");
    check(order_manager.find_order(1) != nullptr, "откат: номер заказа не пропал при откате (ORD-1)");
}

static void test_payment_failure() {
    SETUP_SHOP
    facade.process_input("add product Laptop Gold 2000000 1");
    facade.process_input("create order \"Бедняк\" 1 pickup");
    OperationResult paid = facade.process_input("confirm payment 1");
    check(paid.status == OperationStatus::FAILED_INSUFFICIENT_FUNDS, "оплата: не хватает денег");
    check(order_manager.find_order(1)->get_payment_status() == PaymentStatus::UNPAID, "оплата: статус не изменился");
    check(order_manager.find_order(1)->get_customer()->get_wallet_balance() == 1000000, "оплата: деньги не списаны");
}

static void test_compensation_log_aggregates() {
    CompensationLog log;
    std::string order_of_calls;
    log.add("шаг 1", [&]() { order_of_calls += "1"; return OperationResult::success(); });
    log.add("шаг 2 (падает)", []() { return OperationResult::failure(OperationStatus::FAILED_OTHER, "нет связи"); });
    log.add("шаг 3 (бросает)", []() -> OperationResult { throw std::runtime_error("boom"); });
    log.add("шаг 4", [&]() { order_of_calls += "4"; return OperationResult::success(); });
    OperationResult result = log.run_all();
    check(order_of_calls == "41", "компенсации: обратный порядок и продолжение после сбоя");
    check(!result.is_success() && result.message.find("шаг 2") != std::string::npos && result.message.find("boom") != std::string::npos,
        "компенсации: неоткаченные шаги и исключения попадают в результат");
    check(log.size() == 0, "компенсации: журнал очищен");
}

static void test_facade_delegation() {
    SETUP_SHOP
    check(facade.add_product("Food", "Хлеб", 45, 15).is_success(), "фасад: add_product делегирует менеджеру складов");
    check(warehouse_manager.find_by_id(1) != nullptr, "фасад: товар реально появился на складе");
    check(facade.get_statistics().is_success(), "фасад: статистика через посредника");
}

static void test_log_formatters() {
    logging::LogEvent event("2025-04-07T14:23:01", logging::LogLevel::INFO,
        logging::sources::USER, "add product Smartphone");

    logging::TextFormatter text;
    check(text.format(event) == "[2025-04-07 14:23:01] [INFO] [USER] add product Smartphone",
        "логи: текстовый формат");

    logging::JsonFormatter json;
    check(json.format(event) ==
        "{\"timestamp\": \"2025-04-07T14:23:01\", \"level\": \"INFO\", \"source\": \"USER\", \"message\": \"add product Smartphone\"}",
        "логи: JSON-формат");

    logging::CsvFormatter csv;
    check(csv.format(event) == "2025-04-07 14:23:01;INFO;USER;add product Smartphone",
        "логи: CSV-формат");

    logging::LogEvent tricky("2025-04-07T14:23:01", logging::LogLevel::ERROR,
        logging::sources::ERROR_SOURCE, "bad \"quote\" \\ and\nnewline; semi");
    const std::string json_line = json.format(tricky);
    check(json_line.find("\\\"quote\\\"") != std::string::npos, "логи: JSON экранирует кавычки");
    check(json_line.find("\\\\ and") != std::string::npos, "логи: JSON экранирует обратную косую черту");
    check(json_line.find("\\nnewline") != std::string::npos, "логи: JSON экранирует перевод строки");

    const std::string csv_line = csv.format(tricky);
    int semicolons = 0;
    for (char symbol : csv_line) {
        if (symbol == ';') ++semicolons;
    }
    check(semicolons == 3, "логи: CSV не ломает структуру из-за ';' и переводов строк");
    check(csv_line.find("\"\"quote\"\"") != std::string::npos, "логи: CSV удваивает кавычки");
}

static void test_formatter_and_logger_factories() {
    check(logging::is_supported_formatter("JSON"), "фабрика: формат распознаётся без учёта регистра");
    check(!logging::is_supported_formatter("xml"), "фабрика: неизвестный формат отклоняется");

    bool thrown = false;
    try { logging::create_formatter("xml"); }
    catch (const std::invalid_argument&) { thrown = true; }
    check(thrown, "фабрика: create_formatter бросает на неизвестном формате");

    thrown = false;
    try { logging::create_logger("bogus"); }
    catch (const std::invalid_argument&) { thrown = true; }
    check(thrown, "фабрика: create_logger бросает на неизвестном типе");

    thrown = false;
    try { logging::create_logger("file"); }
    catch (const std::invalid_argument&) { thrown = true; }
    check(thrown, "фабрика: file без имени файла отклоняется");
}

static void test_file_logger_raii() {
    const std::string path = "test_file_logger.json";
    std::remove(path.c_str());
    {
        logging::FileLogger file(path, std::make_unique<logging::JsonFormatter>());
        check(file.is_open(), "FileLogger: файл открыт");
        file.log(logging::LogEvent("2025-04-07T14:23:01", logging::LogLevel::INFO,
            logging::sources::USER, "file test"));
    }

    std::ifstream input(path);
    std::string line;
    std::string content;
    while (std::getline(input, line)) content += line;
    input.close();
    check(content.find("\"source\": \"USER\"") != std::string::npos, "FileLogger: запись попала в файл");
    check(std::remove(path.c_str()) == 0, "FileLogger: файл закрыт после выхода из области видимости");

    bool thrown = false;
    try {
        logging::FileLogger bad("no_such_dir_for_logs/test.log");
    }
    catch (const std::exception&) {
        thrown = true;
    }
    check(thrown, "FileLogger: ошибка открытия файла обнаруживается");

    // Ошибка записи: после закрытия файла логгер не бросает исключение,
    // а сообщает об ошибке в stderr.
    const std::string closed_path = "test_file_logger_closed.log";
    std::remove(closed_path.c_str());
    logging::FileLogger closed(closed_path, std::make_unique<logging::TextFormatter>());
    closed.close();
    std::ostringstream error_capture;
    std::streambuf* old_error = std::cerr.rdbuf(error_capture.rdbuf());
    bool write_threw = false;
    try {
        closed.log(logging::LogEvent("2025-04-07T14:23:01", logging::LogLevel::INFO,
            logging::sources::USER, "write to closed file"));
    }
    catch (...) {
        write_threw = true;
    }
    std::cerr.rdbuf(old_error);
    check(!write_threw && error_capture.str().find("Ошибка") != std::string::npos,
        "FileLogger: ошибка записи не роняет программу и сообщается");
    std::remove(closed_path.c_str());
}

static void test_logging_proxy_switching() {
    std::ostringstream first;
    std::ostringstream second;
    auto proxy = std::make_shared<logging::LoggingProxy>(
        std::make_unique<logging::ConsoleLogger>(std::make_unique<logging::TextFormatter>(), first),
        std::make_unique<logging::TextFormatter>());

    proxy->log(logging::LogEvent("2025-04-07T14:23:01", logging::LogLevel::INFO,
        logging::sources::USER, "first"));
    check(first.str().find("[INFO] [USER] first") != std::string::npos, "прокси: текст по умолчанию");

    proxy->setFormatterFromString("json");
    proxy->log(logging::LogEvent("2025-04-07T14:23:01", logging::LogLevel::INFO,
        logging::sources::USER, "second"));
    check(first.str().find("\"message\": \"second\"") != std::string::npos, "прокси: смена формата на лету");

    proxy->setLogger(std::make_unique<logging::ConsoleLogger>(
        std::make_unique<logging::TextFormatter>(), second));
    proxy->log(logging::LogEvent("2025-04-07T14:23:01", logging::LogLevel::INFO,
        logging::sources::USER, "third"));
    check(second.str().find("\"timestamp\"") != std::string::npos &&
        second.str().find("third") != std::string::npos,
        "прокси: смена логгера сохраняет текущий формат (JSON)");

    proxy->setLoggerFromString("null");
    check(!proxy->is_enabled(), "NullLogger: сообщает, что логирование выключено");
    const size_t before_null = second.str().size();
    proxy->log(logging::LogEvent("2025-04-07T14:23:01", logging::LogLevel::INFO,
        logging::sources::USER, "must be ignored"));
    check(second.str().size() == before_null, "NullLogger: отключение логирования");

    proxy->setLogger(std::make_unique<logging::ConsoleLogger>(
        std::make_unique<logging::TextFormatter>(), second));
    check(proxy->is_enabled(), "прокси: после смены логгера логирование снова включено");
    bool thrown = false;
    try {
        proxy->setLoggerFromString("file", "no_such_dir_for_logs/test.log");
    }
    catch (const std::exception&) {
        thrown = true;
    }
    proxy->log(logging::LogEvent("2025-04-07T14:23:01", logging::LogLevel::INFO,
        logging::sources::USER, "after failure"));
    check(thrown && second.str().find("after failure") != std::string::npos,
        "прокси: при ошибке смены логгера старый остаётся рабочим");

    const std::string path = "test_proxy_switch.log";
    std::remove(path.c_str());
    auto file_proxy = std::make_shared<logging::LoggingProxy>(
        std::make_unique<logging::FileLogger>(path, std::make_unique<logging::TextFormatter>()),
        std::make_unique<logging::TextFormatter>());
    file_proxy->log(logging::LogEvent("2025-04-07T14:23:01", logging::LogLevel::INFO,
        logging::sources::USER, "file record"));
    std::ostringstream sink;
    file_proxy->setLogger(std::make_unique<logging::ConsoleLogger>(nullptr, sink));
    check(std::remove(path.c_str()) == 0, "прокси: старый FileLogger закрыт при переключении");
}

static void test_logging_integration() {
    std::ostringstream captured;
    auto logger = std::make_shared<logging::LoggingProxy>(
        std::make_unique<logging::ConsoleLogger>(std::make_unique<logging::TextFormatter>(), captured),
        std::make_unique<logging::TextFormatter>());

    auto wh_main = std::make_shared<Warehouse>("main", 100);
    auto wh_reserve = std::make_shared<Warehouse>("reserve", 100);
    auto wh_pvz = std::make_shared<Warehouse>("pvz", 100);
    WarehouseManager warehouse_manager({ wh_main, wh_reserve, wh_pvz }, logger);
    OrderManager order_manager(15, logger);
    order_manager.set_warehouses({ wh_main, wh_reserve }, { wh_pvz });
    PaymentSystem payment_system;
    DeliveryService delivery_service;
    ShopMediator mediator(warehouse_manager, order_manager, payment_system, delivery_service, logger);
    ShopFacade facade(warehouse_manager, mediator, logger);

    check(facade.process_input("add product Smartphone \"Phone\" 100 5").is_success(), "логи: товар добавлен");
    check(facade.process_input("create order \"Иван\" 1 pickup").is_success(), "логи: заказ создан");
    check(facade.process_input("change price 1 120").is_success(), "логи: цена изменена");
    check(!facade.process_input("ship order 1").is_success(), "логи: ошибка отправки неоплаченного заказа");

    const std::string logs = captured.str();
    check(logs.find("[INFO] [USER] add product Smartphone") != std::string::npos, "логи: категория USER");
    check(logs.find("[INFO] [WAREHOUSE]") != std::string::npos && logs.find("received") != std::string::npos,
        "логи: категория WAREHOUSE");
    check(logs.find("[INFO] [ORDER]") != std::string::npos && logs.find("order ORD-1 created") != std::string::npos,
        "логи: категория ORDER");
    check(logs.find("[INFO] [PRICE]") != std::string::npos && logs.find("price change") != std::string::npos &&
        logs.find("old=100") != std::string::npos && logs.find("new=120") != std::string::npos,
        "логи: категория PRICE со старой и новой ценой");
    check(logs.find("[ERROR] [ERROR]") != std::string::npos && logs.find("не оплачен") != std::string::npos,
        "логи: категория ERROR");

    check(facade.process_input("set_format json").is_success(), "логи: команда set_format json");
    check(facade.process_input("show products").is_success(), "логи: show products после смены формата");
    check(captured.str().find("\"timestamp\"") != std::string::npos,
        "логи: JSON применился к последующим событиям");

    check(facade.process_input("set_logger null").is_success(), "логи: команда set_logger null");
    const size_t quiet_size = captured.str().size();
    check(facade.process_input("show products").is_success(), "логи: команда работает при выключенном журнале");
    check(captured.str().size() == quiet_size, "логи: NullLogger действительно ничего не пишет");

        // Проверяем повторное включение: новый консольный логгер пишет в std::cout,
    // поэтому на время команды перенаправляем буфер. Формат JSON сохранился.
    std::ostringstream console_capture;
    std::streambuf* old_buffer = std::cout.rdbuf(console_capture.rdbuf());
    check(facade.process_input("set_logger console").is_success(), "логи: команда set_logger console");
    facade.process_input("show products");
    std::cout.rdbuf(old_buffer);
    check(console_capture.str().find("\"source\": \"USER\"") != std::string::npos,
        "логи: после включения логгер снова пишет");
}

static std::string read_all_bytes(const std::string& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input.is_open()) return "";
    return std::string((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
}

static void write_all_bytes(const std::string& path, const std::string& bytes) {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

static void test_lab5_validation_and_crc() {
    check(FileValidator::crc32("123456789") == 0xCBF43926u, "лаб.5: CRC32 соответствует эталону");

    const std::string path = "test_lab5_validation.sav";
    std::remove(path.c_str());
    {
        SETUP_SHOP
        facade.process_input("add product Smartphone \"Phone\" 100 2");
        check(facade.save_shop(path).is_success(), "лаб.5: файл сохранён");
    }
    check(FileValidator::validate(path), "лаб.5: корректный файл проходит валидацию");

    const std::string original = read_all_bytes(path);
    const size_t first_newline = original.find('\n');
    check(first_newline != std::string::npos, "лаб.5: у файла есть заголовок");

    std::string bad_signature = original;
    bad_signature.replace(0, first_newline, "BROKEN_SAVE_V1");
    write_all_bytes(path, bad_signature);
    check(!FileValidator::validate(path), "лаб.5: неверная сигнатура отклоняется");

    std::string bad_version = original;
    const size_t second_start = first_newline + 1;
    const size_t second_end = bad_version.find('\n', second_start);
    bad_version.replace(second_start, second_end - second_start, "2");
    write_all_bytes(path, bad_version);
    check(!FileValidator::validate(path), "лаб.5: неподдерживаемая версия отклоняется");

    std::string bad_checksum = original;
    bad_checksum.back() = static_cast<char>(bad_checksum.back() ^ 0xFF);
    write_all_bytes(path, bad_checksum);
    check(!FileValidator::validate(path), "лаб.5: испорченное тело отклоняется по CRC32");

    std::remove(path.c_str());
}

static void test_lab5_memento_roundtrip() {
    SETUP_SHOP
    facade.process_input("add product Smartphone \"Phone\" 100 5");
    facade.process_input("create order \"Иван\" 1 pickup");
    facade.process_input("activate discount percent 10");

    ShopMemento memento = facade.createMemento();
    check(memento.version == 1, "лаб.5: версия снимка");
    check(memento.productsData.size() == 1, "лаб.5: в снимке есть каталог");
    check(memento.warehousesData.size() == 3 && !memento.warehouseStock.empty(),
        "лаб.5: в снимке есть склады и остатки");
    check(memento.ordersData.size() == 1 && memento.ordersData[0].items.size() == 1,
        "лаб.5: в снимке есть заказ с позициями");
    check(memento.activeDiscounts.size() == 1, "лаб.5: в снимке есть активная скидка");
    check(memento.customersData.size() == 1, "лаб.5: в снимке есть клиент");
    check(memento.shopSettings.maxActiveOrders == 15, "лаб.5: в снимке есть настройки");

    // Снимок должен быть независимой копией, а не ссылкой на живые объекты.
    memento.productsData[0].price = 123456;
    check(warehouse_manager.find_by_id(1)->get_price().get_value() == 100,
        "лаб.5: изменение снимка не меняет живой каталог");
    memento.productsData[0].price = 100;

    const std::string json = ShopSerializer::to_json(memento);
    check(json.find("\"products\"") != std::string::npos &&
        json.find("\"orders\"") != std::string::npos &&
        json.find("\"settings\"") != std::string::npos,
        "лаб.5: JSON содержит все категории");

    ShopMemento parsed = ShopSerializer::from_json(json);
    check(parsed.version == 1 && parsed.productsData.size() == 1 &&
        parsed.warehousesData.size() == 3 && parsed.ordersData.size() == 1 &&
        parsed.activeDiscounts.size() == 1 && parsed.customersData.size() == 1,
        "лаб.5: JSON-сериализация обратима");
    check(parsed.ordersData[0].items[0].priceAtOrder == 100,
        "лаб.5: цена позиции заказа сохраняется");
}

static void test_lab5_save_load_full_state() {
    const std::string path = "test_lab5_full.sav";
    std::remove(path.c_str());

    SETUP_SHOP
    facade.process_input("add product Smartphone \"Phone\" 100 5");
    facade.process_input("add product Laptop \"Laptop\" 200 3");
    facade.process_input("create order \"Иван\" 1 pickup");
    facade.process_input("activate discount percent 10");
    facade.process_input("create order \"Пётр\" 2 pickup");

    check(order_manager.find_order(2) != nullptr &&
        order_manager.find_order(2)->get_discount_amount() == 20.0,
        "лаб.5: активная скидка применена к новому заказу");
    check(facade.process_input("save " + path).is_success(), "лаб.5: команда save");

    // Меняем всё, что должно восстановиться.
    facade.process_input("change price 1 999");
    facade.process_input("add product Food \"Молоко\" 90 10");
    facade.process_input("move product 2 to 2");
    facade.process_input("confirm payment 2");
    facade.process_input("cancel order 1");

    check(warehouse_manager.find_by_id(3) != nullptr, "лаб.5: до загрузки появился третий товар");
    check(warehouse_manager.find_warehouse_id(2) == 2, "лаб.5: до загрузки товар перемещён");
    check(order_manager.find_order(1)->get_status() == OrderStatus::CANCELLED,
        "лаб.5: до загрузки заказ отменён");
    check(order_manager.find_order(2)->get_customer()->get_wallet_balance() < 1000000.0,
        "лаб.5: до загрузки оплата списала деньги");

    check(facade.process_input("load " + path).is_success(), "лаб.5: команда load");

    check(warehouse_manager.find_by_id(1) != nullptr &&
        warehouse_manager.find_by_id(1)->get_price().get_value() == 100,
        "лаб.5: цена товара восстановлена");
    check(warehouse_manager.find_by_id(2) != nullptr &&
        warehouse_manager.find_by_id(2)->get_price().get_value() == 200,
        "лаб.5: цена второго товара восстановлена");
    check(warehouse_manager.find_by_id(3) == nullptr,
        "лаб.5: товар, добавленный после сохранения, исчез");
    check(warehouse_manager.find_warehouse_id(2) == 1,
        "лаб.5: перемещение товара отменено загрузкой");
    check(warehouse_manager.get_stock_quantity(1) == 4 &&
        warehouse_manager.get_stock_quantity(2) == 2,
        "лаб.5: складские остатки восстановлены");

    check(order_manager.find_order(1) != nullptr &&
        order_manager.find_order(1)->get_status() == OrderStatus::PENDING &&
        order_manager.find_order(1)->get_payment_status() == PaymentStatus::UNPAID,
        "лаб.5: статус заказа восстановлен");
    check(order_manager.find_order(2) != nullptr &&
        order_manager.find_order(2)->get_payment_status() == PaymentStatus::UNPAID &&
        order_manager.find_order(2)->get_total_price() == 180.0,
        "лаб.5: заказ со скидкой восстановлен");
    check(order_manager.find_order(2)->get_customer()->get_wallet_balance() == 1000000.0,
        "лаб.5: баланс клиента восстановлен");
    check(order_manager.get_turnover() == 0.0, "лаб.5: оборот восстановлен");
    check(facade.createMemento().deliveryState.pickupFree == 3,
        "лаб.5: занятые слоты доставки восстановлены");
    check(facade.get_history_size() == 0, "лаб.5: история команд очищена после загрузки");
    check(facade.discounts_description().find("percent 10%") != std::string::npos,
        "лаб.5: активная скидка восстановлена");

    // После загрузки счётчики не должны переиспользовать ID.
    check(facade.process_input("add product Tablet \"Tablet\" 50 1").is_success(),
        "лаб.5: после загрузки можно добавить товар");
    check(warehouse_manager.find_by_id(3) != nullptr, "лаб.5: новый товар получил id 3");
    check(facade.process_input("create order \"Новый\" 3 pickup").is_success(),
        "лаб.5: после загрузки можно создать заказ");
    check(order_manager.find_order(3) != nullptr, "лаб.5: новый заказ получил номер 3");

    // Восстановленные заказы должны быть снова подписаны на OrderManager.
    check(facade.process_input("confirm payment 1").is_success(),
        "лаб.5: восстановленный заказ снова принимает команды");
    check(order_manager.find_order(1)->get_payment_status() == PaymentStatus::PAID,
        "лаб.5: наблюдатель OrderManager получает события восстановленного заказа");

    std::remove(path.c_str());
}

static void test_lab5_zero_stock_roundtrip() {
    const std::string path = "test_lab5_zero_stock.sav";
    std::remove(path.c_str());

    SETUP_SHOP
    facade.process_input("add product Smartphone \"Last\" 100 1");
    facade.process_input("create order \"Иван\" 1 pickup");
    check(warehouse_manager.get_stock_quantity(1) == 0,
        "лаб.5: заказ забрал последний экземпляр (остаток 0)");
    check(facade.save_shop(path).is_success(), "лаб.5: сохранение с нулевым остатком");
    check(facade.load_shop(path).is_success(), "лаб.5: загрузка с нулевым остатком");
    check(warehouse_manager.find_by_id(1) != nullptr &&
        warehouse_manager.get_stock_quantity(1) == 0,
        "лаб.5: нулевой остаток восстановлен");
    check(order_manager.find_order(1) != nullptr &&
        order_manager.find_order(1)->get_total_quantity() == 1,
        "лаб.5: заказ с нулевым остатком восстановлен");

    std::remove(path.c_str());
}

static void test_lab5_empty_shop_roundtrip() {
    const std::string path = "test_lab5_empty.sav";
    std::remove(path.c_str());

    SETUP_SHOP
    check(facade.save_shop(path).is_success(), "лаб.5: сохранение пустого магазина");
    check(facade.load_shop(path).is_success(), "лаб.5: загрузка пустого магазина");
    check(warehouse_manager.get_warehouse_count() == 3, "лаб.5: склады пустого магазина восстановлены");
    check(warehouse_manager.find_by_id(1) == nullptr, "лаб.5: пустой каталог восстановлен");
    check(order_manager.get_orders().empty(), "лаб.5: пустой список заказов восстановлен");

    std::remove(path.c_str());
}

static void test_lab5_corrupt_and_atomic_restore() {
    const std::string path = "test_lab5_corrupt.sav";
    const std::string broken = "test_lab5_corrupt_broken.sav";
    std::remove(path.c_str());
    std::remove(broken.c_str());

    SETUP_SHOP
    facade.process_input("add product Smartphone \"Phone\" 100 2");
    check(facade.save_shop(path).is_success(), "лаб.5: сохранение для проверки порчи");

    std::string bytes = read_all_bytes(path);
    bytes.back() = static_cast<char>(bytes.back() ^ 0xFF);
    write_all_bytes(broken, bytes);
    check(!facade.load_shop(broken).is_success(), "лаб.5: повреждённый файл не загружается");
    check(warehouse_manager.find_by_id(1) != nullptr &&
        warehouse_manager.find_by_id(1)->get_price().get_value() == 100,
        "лаб.5: после неудачной загрузки состояние не изменилось");

    ShopMemento memento = facade.createMemento();
    check(!memento.warehouseStock.empty(), "лаб.5: снимок содержит остаток для проверки");
    memento.warehouseStock[0].productId = 999;
    bool threw = false;
    try {
        facade.restore(memento);
    }
    catch (const std::exception&) {
        threw = true;
    }
    check(threw && warehouse_manager.find_by_id(1) != nullptr &&
        warehouse_manager.find_by_id(1)->get_price().get_value() == 100,
        "лаб.5: ошибка restore не оставляет частично загруженное состояние");

    std::remove(path.c_str());
    std::remove(broken.c_str());
}

static void test_lab5_settings_and_discounts() {
    SETUP_SHOP
    facade.process_input("activate discount percent 10");
    facade.process_input("activate discount free_delivery");

    ShopMemento memento = facade.createMemento();
    check(memento.activeDiscounts.size() == 2, "лаб.5: обе скидки попали в снимок");

    memento.shopSettings.region = "Москва";
    memento.shopSettings.vatRate = 20.0;
    memento.shopSettings.maxActiveOrders = 20;
    facade.restore(memento);

    check(order_manager.get_max_active_orders() == 20, "лаб.5: лимит заказов из настроек применён");
    check(payment_system.get_default_region() == "Москва", "лаб.5: регион из настроек применён");
    check(facade.settings_description().find("Москва") != std::string::npos &&
        facade.settings_description().find("20.0") != std::string::npos,
        "лаб.5: настройки восстановлены");
    check(facade.discounts_description().find("percent 10%") != std::string::npos &&
        facade.discounts_description().find("free_delivery") != std::string::npos,
        "лаб.5: скидки восстановлены");
}

static void test_lab6_state_pattern() {
    SimulationController::getInstance().clear();
    SETUP_SHOP
    facade.process_input("add product Smartphone \"Phone\" 100 3");
    facade.process_input("create order \"Иван\" 1 pickup");
    auto order = order_manager.find_order(1);
    check(order && order->get_state_name() == "Created", "лаб.6: начальное состояние Created");
    check(!facade.process_input("pack order 1").is_success(), "лаб.6: из Created нельзя упаковать");

    check(facade.process_input("confirm payment 1").is_success(), "лаб.6: Created -> Paid");
    check(order->get_state_name() == "Paid", "лаб.6: состояние Paid");
    check(facade.process_input("pack order 1").is_success(), "лаб.6: Paid -> Packed");
    check(order->get_state_name() == "Packed", "лаб.6: состояние Packed");
    check(warehouse_manager.get_stock_quantity(1) == 2, "лаб.6: упаковка не меняет резерв");

    check(facade.process_input("cancel order 1").is_success(), "лаб.6: отмена из Packed");
    check(order->get_state_name() == "Cancelled" &&
        order->get_payment_status() == PaymentStatus::REFUNDED,
        "лаб.6: состояние Cancelled и возврат оплаты");
    check(warehouse_manager.get_stock_quantity(1) == 3, "лаб.6: отмена вернула товар на склад");
    check(!facade.process_input("cancel order 1").is_success(),
        "лаб.6: повторная отмена уже отменённого заказа отклоняется");
    check(warehouse_manager.get_stock_quantity(1) == 3,
        "лаб.6: повторная отмена не возвращает резерв дважды");
    check(!order->handleAction("cancel").is_success() &&
        order->get_state_name() == "Cancelled",
        "лаб.6: Cancelled — терминальное состояние State-машины");

    facade.process_input("create order \"Пётр\" 1 pickup");
    auto second = order_manager.find_order(2);
    check(second && second->get_state_name() == "Created", "лаб.6: второй заказ в Created");
    check(facade.process_input("confirm payment 2").is_success(), "лаб.6: второй заказ оплачен");
    check(facade.process_input("pack order 2").is_success(), "лаб.6: второй заказ упакован");
    ShopMemento packedMemento = facade.createMemento();
    check(!packedMemento.ordersData.empty() && packedMemento.ordersData[1].status == "PACKED",
        "лаб.6: состояние Packed сохраняется в Memento");
    facade.restore(packedMemento);
    second = order_manager.find_order(2);
    check(second && second->get_state_name() == "Packed" &&
        warehouse_manager.get_stock_quantity(1) == 2,
        "лаб.6: Packed восстанавливается из Memento с резервом");
    check(facade.process_input("ship order 2").is_success(), "лаб.6: второй заказ отправлен");
    check(!facade.process_input("cancel order 2").is_success(),
        "лаб.6: после Shipped отмена запрещена");
    check(facade.process_input("deliver order 2").is_success(), "лаб.6: Shipped -> Delivered");
    check(second->get_state_name() == "Delivered", "лаб.6: состояние Delivered");
    check(!facade.process_input("cancel order 2").is_success(), "лаб.6: доставленный заказ нельзя отменить");
    check(!facade.process_input("deliver order 2").is_success(), "лаб.6: Delivered — терминальное состояние");
}

static void test_lab6_singleton_and_b2c() {
    SimulationController::getInstance().clear();
    ShopSystem<B2CRules, 1>::resetInstance();
    auto& system = ShopSystem<B2CRules, 1>::getInstance(B2CRules());
    auto& again = ShopSystem<B2CRules, 1>::getInstance(B2CRules());
    check(&system == &again, "лаб.6: getInstance возвращает тот же Singleton");
    check(!std::is_copy_constructible<ShopSystem<B2CRules, 1>>::value &&
        !std::is_copy_assignable<ShopSystem<B2CRules, 1>>::value &&
        !std::is_move_constructible<ShopSystem<B2CRules, 1>>::value,
        "лаб.6: Singleton запрещает копирование и перемещение");
    check(system.initialize(), "лаб.6: B2C инициализируется");
    auto memento = system.createMemento();
    check(memento.productsData.size() == 12, "лаб.6: B2C создаёт 12 товаров");
    bool smallLots = true;
    for (const auto& stock : memento.warehouseStock) {
        if (stock.quantity < 1 || stock.quantity > 3) smallLots = false;
    }
    check(smallLots, "лаб.6: B2C использует малые партии 1-3 шт.");
    check(system.getBudget() == 100000.0, "лаб.6: B2C устанавливает ограниченный бюджет");
    check(system.getRules().getOrderQuantity() == 1 &&
        system.getRules().getPreferredDeliveryType() == DeliveryType::PICKUP &&
        system.getRules().getMaxOrdersPerTurn() == 3,
        "лаб.6: B2C-геттеры режима различают поведение");

    system.run();
    check(system.isVictory() && !system.isDefeat(), "лаб.6: B2C победа по 20 заказам");
    check(system.getCompletedOrders() >= 20, "лаб.6: B2C обработал 20 заказов");
    check(system.getScore(0) >= 20.0, "лаб.6: B2C начислены очки оператору");
    check(!system.isActive(), "лаб.6: сессия завершена");

    const std::string simulation_log = read_all_bytes("simulation.log");
    check(simulation_log.find("[ORDER]") != std::string::npos &&
        simulation_log.find("PACKED") != std::string::npos,
        "лаб.6: переходы состояний записаны в лог");

    bool thrown = false;
    try {
        (void)ShopSystem<B2CRules, 1>::getInstance(B2CRules(5000.0, 80));
    }
    catch (const std::exception&) {
        thrown = true;
    }
    check(thrown, "лаб.6: другая конфигурация требует явного resetInstance");

    ShopSystem<B2CRules, 1>::resetInstance();
    auto& lowBudget = ShopSystem<B2CRules, 1>::getInstance(B2CRules(0.0, 80));
    check(lowBudget.initialize() && lowBudget.isDefeat(), "лаб.6: B2C поражение при нулевом бюджете");
    lowBudget.run();
    check(lowBudget.isDefeat() && !lowBudget.isVictory(), "лаб.6: условие поражения срабатывает");
    ShopSystem<B2CRules, 1>::resetInstance();
}

static void test_lab6_b2b_and_two_operators() {
    SimulationController::getInstance().clear();
    ShopSystem<B2BRules, 1>::resetInstance();
    auto& b2b = ShopSystem<B2BRules, 1>::getInstance(B2BRules());
    check(b2b.initialize(), "лаб.6: B2B инициализируется");
    auto memento = b2b.createMemento();
    check(memento.productsData.size() == 4, "лаб.6: B2B создаёт 4 товара");
    bool bulkLots = true;
    for (const auto& stock : memento.warehouseStock) {
        if (stock.quantity < 10) bulkLots = false;
    }
    check(bulkLots, "лаб.6: B2B использует крупные партии от 10 шт.");
    check(b2b.getBudget() == 1000000.0, "лаб.6: B2B устанавливает высокий бюджет");
    check(b2b.getRules().getOrderQuantity() == 10 &&
        b2b.getRules().getPreferredDeliveryType() == DeliveryType::POST &&
        b2b.getRules().getMaxOrdersPerTurn() == 2 &&
        b2b.getRules().getMaxTurns() == 40,
        "лаб.6: B2B-геттеры режима различают поведение");

    check(b2b.getFacade().change_price(1, 12345).is_success(), "лаб.6: изменение цены в B2B");
    b2b.restore(memento);
    check(b2b.getFacade().get_product_snapshot(1) != nullptr &&
        b2b.getFacade().get_product_snapshot(1)->get_price().get_value() == 12000,
        "лаб.6: ShopSystem интегрирован с Memento/restore");

    b2b.run();
    check(b2b.isVictory() && b2b.getTurnover() >= 500000.0,
        "лаб.6: B2B победа по обороту 500 000 руб.");
    check(b2b.getCompletedOrders() > 0, "лаб.6: B2B обработал заказы");
    ShopSystem<B2BRules, 1>::resetInstance();

    ShopSystem<B2CRules, 2>::resetInstance();
    auto& two = ShopSystem<B2CRules, 2>::getInstance(B2CRules());
    check(two.getOperatorCount() == 2, "лаб.6: поддержка двух операторов");
    check(two.initialize(), "лаб.6: B2C/2 инициализируется");
    check(two.getCurrentOperator() == 0, "лаб.6: первый ход у оператора 1");
    check(two.nextTurn() && two.getCurrentOperator() == 1 && two.getTurn() == 2,
        "лаб.6: nextTurn передаёт ход оператору 2");
    two.endSimulation();
    ShopSystem<B2CRules, 2>::resetInstance();

    auto& run = ShopSystem<B2CRules, 2>::getInstance(B2CRules());
    run.run();
    check(run.isVictory(), "лаб.6: B2C/2 завершает симуляцию победой");
    const auto scores = run.getScores();
    check(scores.size() == 2 && scores[0] > 0.0 && scores[1] > 0.0,
        "лаб.6: у операторов раздельный учёт очков");
    check(scores[0] + scores[1] >= 20.0, "лаб.6: суммарно учтены все доставленные заказы");
    check(run.getWinningOperator() == 1 || run.getWinningOperator() == 2,
        "лаб.6: определён лидер по очкам");
    ShopSystem<B2CRules, 2>::resetInstance();
}

static void test_lab6_commands_and_routing() {
    SimulationController::getInstance().clear();
    SETUP_SHOP
    OperationResult start = facade.process_input("start_simulation B2C 1");
    check(start.is_success(), "лаб.6: команда start_simulation");
    check(SimulationController::getInstance().getCurrent() != nullptr,
        "лаб.6: текущая сессия симуляции установлена");

    check(facade.process_input("create order \"Оператор 1\" 1:1 pickup").is_success(),
        "лаб.6: команда оператора маршрутизируется в симуляцию");
    check(facade.process_input("confirm payment 1").is_success(), "лаб.6: оплата в симуляции");
    check(facade.process_input("pack order 1").is_success(), "лаб.6: упаковка в симуляции");
    check(facade.process_input("ship order 1").is_success(), "лаб.6: отправка в симуляции");
    check(facade.process_input("deliver order 1").is_success(), "лаб.6: доставка в симуляции");

    IShopSimulation* current = SimulationController::getInstance().getCurrent();
    check(current != nullptr && current->getFacade().find_order(1) != nullptr &&
        current->getFacade().find_order(1)->get_state_name() == "Delivered",
        "лаб.6: команды оператора изменили состояние заказа в сессии");
    check(current != nullptr && current->getScore(0) == 1.0,
        "лаб.6: доставка начислила очко оператору");

    check(facade.process_input("next_turn").is_success(), "лаб.6: команда next_turn");
    check(facade.process_input("end_simulation").is_success(), "лаб.6: команда end_simulation");
    check(SimulationController::getInstance().getCurrent() == nullptr,
        "лаб.6: после end_simulation сессия сброшена");
    SimulationController::getInstance().clear();
    ShopSystem<B2CRules, 1>::resetInstance();
}

int main() {
    test_tokenizer();
    test_chain();
    test_ids_and_factory();
    test_history();
    test_mediator_happy_path();
    test_precondition_failures_change_nothing();
    test_rollback_on_placement_failure();
    test_payment_failure();
    test_compensation_log_aggregates();
    test_facade_delegation();
    test_log_formatters();
    test_formatter_and_logger_factories();
    test_file_logger_raii();
    test_logging_proxy_switching();
    test_logging_integration();
    test_lab5_validation_and_crc();
    test_lab5_memento_roundtrip();
    test_lab5_save_load_full_state();
    test_lab5_zero_stock_roundtrip();
    test_lab5_empty_shop_roundtrip();
    test_lab5_corrupt_and_atomic_restore();
    test_lab5_settings_and_discounts();
    test_lab6_state_pattern();
    test_lab6_singleton_and_b2c();
    test_lab6_b2b_and_two_operators();
    test_lab6_commands_and_routing();
    std::cout << "\nПройдено: " << passed << ", провалено: " << failed << "\n";
    return failed == 0 ? 0 : 1;
}
