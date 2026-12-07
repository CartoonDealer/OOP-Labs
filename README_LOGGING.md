# Лабораторная работа №4. Подсистема логирования интернет-магазина

Работа выполнена поверх проектов лабораторных №1–3: существующие классы и команды
(`WarehouseManager`, `ShopMediator`, `ShopFacade`, цепочка обязанностей, команды,
`OrderManager`, `Warehouse`, `Product`, `Order`, старое меню `legacy`) сохранены.
Новый функционал добавлен отдельными файлами и внедрён в существующие подсистемы.

## Что добавлено

| Файл | Назначение |
|---|---|
| `log_level.h` | Уровни `INFO`, `WARNING`, `ERROR`, `ALERT` и их строковые имена |
| `log_event.h/.cpp` | Структура `LogEvent` (`timestamp`, `level`, `source`, `message`) и `getCurrentTimestamp()` |
| `i_log_formatter.h` | Интерфейс адаптера формата |
| `text_formatter.h/.cpp` | Текстовый формат |
| `json_formatter.h/.cpp` | JSON-формат и экранирование специальных символов |
| `csv_formatter.h/.cpp` | CSV-формат (разделитель `;`), замена `;`/переводов строк и экранирование кавычек |
| `log_formatter_factory.h/.cpp` | Фабрика адаптеров: `text` / `json` / `csv` |
| `i_logger.h` | Интерфейс логгера: `log(const LogEvent&)`, `setFormatter(...)`, `write(...)` |
| `console_logger.h/.cpp` | Вывод в консоль |
| `file_logger.h/.cpp` | Вывод в файл, RAII-владение `std::ofstream` |
| `null_logger.h/.cpp` | «Нулевой» логгер (отключение логирования) |
| `logger_factory.h/.cpp` | Фабрика логгеров: `console` / `file` / `null` |
| `log_proxy.h/.cpp` | Паттерн «Прокси»: смена логгера и формата в рантайме |
| `error_handler.h/.cpp` | Единая точка записи ошибок/предупреждений (источник `ERROR`) |
| `set_logger_handler.h/.cpp` | Команда `set_logger` в цепочке обязанностей |
| `set_format_handler.h/.cpp` | Команда `set_format` в цепочке обязанностей |
| `logging_demo.h/.cpp` | Четыре демонстрационных сценария |

Старый `LoggingProxy` из лаб. 3 (`logging_proxy.h/.cpp`) удалён: его функцию
трассировки ввода теперь выполняет `ShopFacade::process_input`, который пишет
события `USER` в новую подсистему. В проекте остался один класс `LoggingProxy`
(в пространстве имён `logging`), поэтому дублирования имён больше нет.

## Архитектура

```
                        +-----------------------------+
ShopFacade  ----------> |  logging::ILogger           |
WarehouseManager        |  (shared_ptr<ILogger>)      |
OrderManager    ------> +--------------+--------------+
ShopMediator                           |
                                       v
                            logging::LoggingProxy
                            +----------------------+
                            | formatter_           |  unique_ptr<ILogFormatter>
                            | current_logger_      |  unique_ptr<ILogger>
                            +----------+-----------+
                                       |
              +------------------------+------------------------+
              v                        v                        v
      ConsoleLogger             FileLogger                 NullLogger
              \_______________________|________________________/
                                      |
                              std::ostream / std::ofstream

Форматтеры (Adapter): TextFormatter, JsonFormatter, CsvFormatter
Фабрики: create_formatter("text|json|csv"), create_logger("console|file|null")
```

`LoggingProxy::log()` вызывает `formatter_->format(event)` и передаёт **готовую
строку** текущему логгеру через `ILogger::write()`. Поэтому формат применяется
ровно один раз и сохраняется при смене логгера. Логгеры, используемые напрямую,
форматируют событие сами через свой `setFormatter`/`log`.

## Интеграция с системой магазина

| Подсистема | Что логируется | Источник |
|---|---|---|
| `ShopFacade::process_input` | любая введённая пользователем команда | `USER` |
| `ErrorHandler::report_error` | ошибка выполнения команды | `ERROR`, уровень `ERROR` |
| `OrderManager::create_order` | создание заказа | `ORDER` |
| `OrderManager::on_order_event` | смена статуса заказа/оплаты | `ORDER` |
| `OrderManager::rollback_order` | откат заказа (компенсация) | `ORDER` |
| `WarehouseManager::add_product` | приём товара | `WAREHOUSE` |
| `WarehouseManager::change_quantity` | приём/отгрузка (в т.ч. резерв) | `WAREHOUSE` |
| `WarehouseManager::move_product` | перемещение между складами | `WAREHOUSE` |
| `WarehouseManager::remove_product` | списание | `WAREHOUSE` |
| `WarehouseManager::change_price` | старая цена → новая цена | `PRICE` |
| `ShopMediator` | предупреждения и незавершённый откат | `ERROR` (`WARNING`/`ALERT`) |

`ShopMediator` передаёт логгер в `OrderManager`, поэтому смена логгера/формата
в прокси сразу действует на весь магазин.

### Единое строковое представление ключевых классов

Для `Product`, `Order` и `Warehouse` определён `operator<<`:

- `Product` — через виртуальный `print()` конкретного типа товара;
- `Order` — краткая однострочная строка вида
  `order #ORD-1 [PENDING/UNPAID] client=Иван items=1 total=100 руб. delivery=pickup`;
  подробное многострочное представление для меню вынесено в `print_detailed()`;
- `Warehouse` — `warehouse "Главный склад" [1/100 cells]`.

Эти представления используются в сообщениях `WAREHOUSE`, `PRICE` и `ORDER`.

## Категории событий (5 из 5)

```
[2026-11-29 23:21:06] [INFO] [USER] add product Smartphone "Demo Smartphone" 100 2
[2026-11-29 23:21:06] [INFO] [WAREHOUSE] warehouse "Главный склад" [1/100 cells]: received 2 units of [Обычный товар] ...
[2026-11-29 23:21:06] [INFO] [ORDER] order ORD-1 created, status PENDING | order #ORD-1 [PENDING/UNPAID] ...
[2026-11-29 23:21:06] [INFO] [PRICE] price change: [Обычный товар] ID: 1 | ... old=100 new=850 (user: shop_operator)
[2026-11-29 23:21:06] [ERROR] [ERROR] command: Заказ ORD-1 не оплачен, отправка невозможна
```

В системе нет аутентификации, поэтому в событии изменения цены пользователь
обозначен как `shop_operator`.

## Форматы

Исходное событие:
`timestamp=2025-04-07T14:23:01, level=INFO, source=USER, message="add product Smartphone"`.

| Формат | Строка |
|---|---|
| text | `[2025-04-07 14:23:01] [INFO] [USER] add product Smartphone` |
| json | `{"timestamp": "2025-04-07T14:23:01", "level": "INFO", "source": "USER", "message": "add product Smartphone"}` |
| csv | `2025-04-07 14:23:01;INFO;USER;add product Smartphone` |

Особенности:

- JSON: экранируются `"`, `\`, `\n`, `\r`, `\t`, `\b`, `\f` и управляющие
  символы (`\u00XX`); UTF-8 сохраняется как есть.
- CSV: `;` и переводы строк внутри полей заменяются пробелами; кавычки
  удваиваются, поле при необходимости обрамляется кавычками. Структура
  `timestamp;level;source;message` не ломается.

## Команды управления

```
set_logger console
set_logger file logs.json
set_logger null
set_format text
set_format json
set_format csv
```

Команды обрабатываются цепочкой обязанностей (`SetLoggerHandler`,
`SetFormatHandler`) и вызывают методы `LoggingProxy`. Ошибка открытия файла не
ломает текущий логгер: сначала создаётся новый логгер, и только потом старый
заменяется (`std::unique_ptr`, строгая гарантия исключения).

## Демонстрация

В интерактивном режиме:

```
> demo logging
```

или отдельным запуском:

```
OOP Lab1.exe --logging-demo
```

Полный прогон лаб. 1–4: `OOP Lab1.exe --demo`.

Четыре сценария (`logging_demo.cpp`):

1. Консоль + текстовый формат: `set_logger console`, `set_format text`,
   добавление товара и создание заказа.
2. Файл + JSON: `set_logger file logs.json`, `set_format json`, изменение цены;
   затем переключение обратно на консоль, закрытие файла по RAII и вывод
   содержимого `logs.json`.
3. Ошибка и отключение: `ship order 1` для неоплаченного заказа (событие
   `ERROR`), `set_logger null`, `cancel order 1` (в журнал ничего не пишется),
   `set_logger console`, `show statistics`.
4. Переключение форматов на лету: `set_format csv`, `show products`,
   `change price`, `set_format text`, `show products`.

Демонстрация создаёт отдельный изолированный магазин, поэтому её результат
воспроизводим и не зависит от ранее введённых команд.

## Сборка и тесты

Visual Studio: открыть `OOP Lab1.sln`, собрать `Debug|x64`, запустить
`OOP Lab1.exe` с параметром `--logging-demo`.

CMake:

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
build\Debug\run_tests.exe
```

Тесты (`tests/run_tests.cpp`) дополнительно проверяют:

- точный вывод всех трёх форматов;
- экранирование JSON и CSV;
- фабрики форматов и логгеров и обработку неизвестных типов;
- открытие/закрытие файла по RAII и ошибку открытия;
- смену логгера и формата через прокси, сохранение формата при смене логгера;
- `NullLogger` (в журнал ничего не пишется);
- закрытие старого файлового логгера при переключении;
- строгую гарантию: при неудачной смене логгера старый продолжает работать;
- все пять категорий событий, формируемых реальными командами магазина.

## Соответствие критериям оценки

| № | Требование | Где реализовано |
|---|---|---|
| 1 | Минимум 5 категорий событий | `USER`, `ORDER`, `PRICE`, `WAREHOUSE`, `ERROR` (см. таблицу интеграции) |
| 2 | Запись в файл с именем при инициализации | `FileLogger(path, formatter)` |
| 3 | Запись в консоль | `ConsoleLogger` |
| 4 | Безопасная работа с файлами (RAII) | `std::ofstream` — член `FileLogger`; открытие проверяется, деструктор закрывает; смена логгера закрывает старый файл |
| 5 | Единое строковое представление и его использование в логах | `operator<<` для `Product`, `Order`, `Warehouse`; используется в событиях |
| 6 | Паттерн «Адаптер», минимум 3 формата | `ILogFormatter` + `TextFormatter`, `JsonFormatter`, `CsvFormatter` |
| 7 | Паттерн «Прокси», переключение без изменения клиентского кода | `logging::LoggingProxy` + команды `set_logger`/`set_format` |

## Примечания

- Прежний `LoggingProxy` из лаб. 3 удалён; ввод пользователя теперь логируется
  в `ShopFacade::process_input` как событие `USER`. По умолчанию новый журнал
  выводит события в консоль в текстовом формате; файл задаётся командой
  `set_logger file <имя файла>`.
- Изменение цен в проекте выполняет `WarehouseManager::change_price` (подсистема
  управления ценами), поэтому событие `PRICE` формируется там; отдельный
  `PriceManager` не добавлялся, чтобы не дублировать существующую логику.
