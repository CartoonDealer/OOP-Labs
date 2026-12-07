// Простые тесты без внешних библиотек: парсинг, история команд, посредник (в т.ч. откаты), фасад,
// подсистема логирования из лаб. 4, снимок/сохранение/загрузка из лаб. 5.
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>
#include "compensation_log.h"
#include "console_logger.h"
#include "csv_formatter.h"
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
    std::cout << "\nПройдено: " << passed << ", провалено: " << failed << "\n";
    return failed == 0 ? 0 : 1;
}
