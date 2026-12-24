# Лабораторная работа №6. Симуляция магазина с бизнес-правилами

Работа выполнена поверх проекта лабораторных №1–5. Сохранены каталог, склады,
заказы, оплата, доставка, скидки, логирование, сохранение/загрузка (Memento) и
все прежние команды. Добавлена пошаговая симуляция с двумя режимами правил,
паттерном «Состояние» для заказов, параметризованным Singleton-классом
`ShopSystem<Rules, OperatorsCount>` и командами управления сессией.

## Архитектура

```
BusinessRules --(setup/checkVictory/checkDefeat)--> IShopSimulation
IShopSimulation  <----------------------- ShopSimulationCore
   ^                                          ^
   |                                          |
ShopSystem<B2CRules, 1>              ShopSystem<B2CRules, 2>
ShopSystem<B2BRules, 1>              ShopSystem<B2BRules, 2>
   |                                          |
   +--- rules_ : BusinessRules -----> B2CRules / B2BRules
   +--- facade_ : ShopFacade (лаб. 1-5)
   +--- currentOperator_, turn_, actionsLeft_, scores_, budget_, gameActive_

Order  --state_-->  OrderState
                     ├─ CreatedState   (pay / cancel)
                     ├─ PaidState      (pack / cancel)
                     ├─ PackedState    (ship / cancel)
                     ├─ ShippedState   (deliver)
                     ├─ DeliveredState (terminal)
                     └─ CancelledState (terminal)
```

`BusinessRules` зависит от `IShopSimulation` — нешаблонного интерфейса, который
реализует `ShopSystem<Rules, OperatorsCount>`. Стрелка
`BusinessRules → IShopSimulation` означает, что виртуальные методы правил
работают с базовым интерфейсом и не зависят от конкретной параметризации
шаблона; в сигнатурах задания `setup(ShopSystem&)` / `checkVictory(const
ShopSystem&)` этой ролью выступает `IShopSimulation&` / `const IShopSimulation&`.

## Шаблон и Singleton

- `ShopSystem<Rules, OperatorsCount>` — шаблон по типу правил и целочисленному
  числу операторов; копирование и перемещение удалены.
- Для `OperatorsCount == 1` используется основной шаблон, для `2` —
  частичная специализация `ShopSystem<Rules, 2>` с очередностью ходов и
  раздельными очками операторов (метод `getWinningOperator()`).
- `getInstance(const Rules&)` создаёт единственный экземпляр для специализации
  через function-local static (`static std::unique_ptr<ShopSystem> instance`),
  безопасно инициализируемый в C++17.
- Повторный `getInstance` с той же конфигурацией возвращает ту же сессию.
  Если правила отличаются, выбрасывается `std::runtime_error` — требуется
  явный `resetInstance()`. `start_simulation` сбрасывает все четыре сессии.
- `ShopSimulationController` хранит указатель на текущую сессию для команд
  `start_simulation`, `next_turn`, `end_simulation`.

## Бизнес-правила

| Правило | B2CRules | B2BRules |
|---|---|---|
| `setup` | 12 товаров, партии 1–3 шт. | 4 товара, партии 50/40/30/20 шт. |
| Бюджет | 100 000 руб. (настраиваемый) | 1 000 000 руб. |
| `maxOrdersPerTurn` | 3 | 2 |
| Количество в автозаказе | 1 | 10 |
| Доставка | pickup | post (медленная) |
| Победа | 20 обработанных (доставленных) заказов | оборот ≥ 500 000 руб. |
| Поражение | бюджет ≤ 0 или склад пуст | ходов больше лимита, падение оборота > 50% или склад пуст |
| Лимит ходов | 80 (настраиваемый) | 40 (настраиваемый) |

`B2CRules(0, 80)` используется в демо для детерминированного поражения по
бюджету. Правила реально влияют на стартовый ассортимент, бюджет, лимит
заказов/действий, выбор доставки, количество товара в заказе и завершение.

## Паттерн «Состояние»

Состояния заказов: `Created`, `Paid`, `Packed`, `Shipped`, `Delivered`,
дополнительно терминальное `Cancelled`.

- `Created` ≡ прежний `PENDING` + `UNPAID`; допустимы `pay` и `cancel`.
- `Paid` — `PENDING` + `PAID`; допустимы `pack` и `cancel`.
- `Packed` — новый `OrderStatus::PACKED`; допустимы `ship` и `cancel`.
- `Shipped` — `SHIPPED`; допустимо `deliver`.
- `Delivered` — терминальное; действия игнорируются/отклоняются.
- `Cancelled` — терминальное; при оплаченном заказе выставляется `REFUNDED`.

`Order` хранит `std::unique_ptr<OrderState> state_`, методы `setState(...)`,
`handleAction(...)`, `get_state_name()`, `synchronize_state()`. Смена состояния
вызывает `exit()` старого и `enter()` нового состояния; `enter()` обновляет
прежние поля `status`/`payment_status`, поэтому Observer, `OrderManager`,
складская синхронизация, `DeliveryProxy` и логирование продолжают работать.
Переход из `Packed` в `Shipped` проверяет наличие доставки.

Старые команды сохранены:
- `confirm payment` — Created → Paid;
- `pack order` — Paid → Packed;
- `ship order` — Packed → Shipped (для совместимости `ship order` из
  `PENDING`+`PAID` сначала автоматически выполняет `pack`);
- `deliver order` — Shipped → Delivered;
- `cancel order` — разрешена из Created/Paid/Packed, из Shipped и Delivered —
  нет.

При отмене до Shipped товар возвращается на склад и слот доставки
освобождается ровно один раз; `OrderManager::sync_inventory` сохраняет
резерв для `PACKED` и освобождает его только при отправке/отмене.

## Инвариант отмены

Отмена разрешена только до `Shipped`: из `Created`, `Paid` и `Packed`.
Терминальность обеспечивается State-машиной: `CancelledState` не принимает
повторный `cancel`, а `ShippedState`/`DeliveredState` — любой `cancel`.

Финансовые и складские эффекты (возврат оплаты, возврат товара на склад,
освобождение слота доставки) выполняет `ShopMediator::cancel_order()` один раз
и только после проверки текущего статуса/состояния заказа; затем
`OrderManager`/`Order::handleAction("cancel")` переводят заказ в терминальное
`Cancelled`. `CancelOrderCommand` намеренно не undoable и не содержит
побочных эффектов, поэтому повторный вызов команды отклоняется проверкой
`ShopMediator`/`OrderManager`, а количество товара на складе не меняется
повторно. Это проверено тестами (повторная отмена через фасад и повторный
`Order::handleAction("cancel")`).

## Команды

```
start_simulation B2C 1
start_simulation B2C 2
start_simulation B2B 1
start_simulation B2B 2
next_turn
end_simulation

pack order <id>
deliver order <id>
```

Пока симуляция активна, обычные команды (`create order`, `confirm payment`,
`pack order`, `ship order`, `deliver order`, `change price`, `add product`,
`activate discount`...) из интерактивного фасада маршрутизируются в
`ShopSystem::processAction()` и уменьшают счётчик действий за ход.
`next_turn` меняет оператора, `end_simulation` выводит итог и сбрасывает
текущую сессию.

## Демонстрация

```
OOP Lab1.exe --simulation-demo
```

или в интерактивном режиме:

```
> demo simulation
```

Пять сценариев (`simulation_demo.cpp`):

1. `B2C`, один оператор: `run()` доводит до 20 доставленных заказов
   (победа).
2. `B2B`, один оператор: оборот превышает 500 000 руб. (победа).
3. `B2C`, два оператора: поочерёдные ходы, раздельные очки (например 11 и 9),
   определяется лидер.
4. Путь заказа: `Created → Paid → Packed → Shipped → Delivered` через
   команды `processAction` / `ShopFacade`.
5. Завершение по поражению: `B2CRules(0, 80)` срабатывает условие бюджета,
   выводится итоговый результат `endSimulation()`.

Все переходы статусов пишутся в `simulation.log` через подсистему логирования
лаб. 4. `ShopSystem::createMemento()/restore()` делегируют в
`ShopFacade::createMemento()/restore()` (Memento лаб. 5).

## Сборка и проверка

Visual Studio: собрать `OOP Lab1.sln` (`Debug|x64`) и запустить
`OOP Lab1.exe --simulation-demo`.

CMake:

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
build\Debug\run_tests.exe
```

Тесты (`tests/run_tests.cpp`) проверяют:

- все переходы `Created → Paid → Packed → Shipped → Delivered`, запрет
  недопустимых действий, отмену из `Packed`, терминальность `Delivered`;
- singleton: повторный `getInstance` возвращает тот же объект, другая
  конфигурация требует `resetInstance`, затем создаётся новая сессия;
- B2C: 12 товаров, партии 1–3, бюджет, победа по 20 заказам, поражение по
  нулевому бюджету;
- B2B: 4 товара, партии ≥10, высокий бюджет, победа по обороту 500 000;
- двух операторов: `nextTurn` меняет оператора, очки разделяются, лидер
  определяется;
- команды `start_simulation`, `next_turn`, `end_simulation` и маршрутизацию
  команд оператора;
- запись переходов состояний в лог;
- интеграцию `ShopSystem` с Memento/`restore`.

Всего в проекте выполняется **238 проверок**, из них 68 относятся к лаб. 6.

## Соответствие критериям оценки

| № | Требование | Где реализовано |
|---|---|---|
| 1 | Два режима (B2C/B2B), пошаговая симуляция, передача хода, победа/поражение | `B2CRules`, `B2BRules`, `ShopSimulationCore::run/nextTurn/processAction`, `ShopSystem` |
| 2 | Параметризация правилами и числом участников | `ShopSystem<Rules, OperatorsCount>`, `BusinessRules`, `start_simulation` |
| 3 | Минимум 2 набора правил | `b2c_rules.cpp`, `b2b_rules.cpp` |
| 4 | Разное поведение для 1 и 2 участников | основной шаблон + частичная специализация `ShopSystem<Rules,2>`, `scores_`, `getWinningOperator` |
| 5 | Паттерн «Состояние» | `order_state.h`, `order_states.*`, `Order::setState/handleAction` |
| 6 | Singleton для `ShopSystem` | `shop_system.h`: приватный конструктор, удалённое копирование, function-local static, `resetInstance` |

## Результаты демонстрационных сценариев

| Сценарий | Результат |
|---|---|
| B2C, 1 оператор | победа, 20 доставленных заказов, 7 ходов, 20 очков |
| B2B, 1 оператор | победа, 4 заказа, оборот 601 750 руб., 3 хода |
| B2C, 2 оператора | победа, 20 заказов, очки 11 / 9, лидер — оператор 1 |
| Путь заказа | Created → Paid → Packed → Shipped → Delivered |
| B2C с бюджетом 0 | поражение по `checkDefeat`, итоговый отчёт `endSimulation()` |

## Выводы

Шаблон `ShopSystem<Rules, OperatorsCount>` позволил параметризовать приложение
и правилами, и числом операторов без изменения `ShopFacade`, `Warehouse`,
`OrderManager` и `DeliveryService`. Паттерн «Состояние» вынес допустимые
действия и переходы заказа в отдельные классы, сохранив прежние Observer,
складской резерв, возврат средств и `DeliveryProxy`. Singleton с явным
`resetInstance()` и проверкой конфигурации не позволяет молча подменить
правила уже созданной сессии.

## Примечания

- `ShopSystem` владеет собственным экземпляром `ShopFacade` (со всеми
  подсистемами лаб. 1–5), поэтому симуляция не смешивает состояние с
  интерактивным магазином. Интерактивный фасад при активной сессии
  маршрутизирует команды оператора в `processAction()`.
- Singleton один на специализацию шаблона; `SimulationController` гарантирует
  одну текущую учебную сессию, а `start_simulation` явно сбрасывает сессии.
- Memento сохраняет состояние магазина (`ShopFacade`), а служебные поля
  симуляции (ход, очки, бюджет) живут в сессии; интеграция выполнена через
  `createMemento()/restore()`.
