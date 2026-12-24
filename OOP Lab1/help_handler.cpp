#include "help_handler.h"

std::optional<OperationResult> HelpHandler::handle(const std::vector<std::string>& tokens) {
    if (!starts_with(tokens, "help")) return pass_to_next(tokens);

    return OperationResult::success(
        "=== СПИСОК ДОСТУПНЫХ КОМАНД ===\n"
        "  help\n"
        "  add product <type> <name> <price> <quantity>   (type: Smartphone, Laptop, Tablet, Headphones, Food, Chemical, Other)\n"
        "  change price <id> <new_price>\n"
        "  change quantity <id> <delta>                    (delta может быть отрицательной)\n"
        "  move product <id> to <warehouse_id>\n"
        "  remove product <id>\n"
        "  create order <customer> <id[:qty],id[:qty],...> <courier|pickup|post>\n"
        "  cancel order <id>\n"
        "  confirm payment <id>\n"
        "  ship order <id>\n"
        "  show products\n"
        "  show orders\n"
        "  show statistics\n"
        "  pack order <id>                                (Paid -> Packed)\n"
        "  deliver order <id>                             (Shipped -> Delivered)\n"
        "  start_simulation <B2C|B2B> <1|2>               (запуск симуляции лаб. 6)\n"
        "  next_turn                                      (следующий оператор/ход)\n"
        "  end_simulation                                 (завершить симуляцию)\n"
        "  save <имя файла>                                (сохранить полный снимок состояния)\n"
        "  load <имя файла>                                (загрузить снимок; текущее состояние заменяется)\n"
        "  activate discount <percent|cashback|free_delivery> <значение>\n"
        "  set_logger console | set_logger file <имя файла> | set_logger null\n"
        "  set_format text | set_format json | set_format csv\n"
        "  undo                                            (отмена последней отменяемой команды)\n"
        "  demo [1-5|logging|save|simulation]             (демонстрационные сценарии)\n"
        "  legacy                                          (старое меню из лаб. 1-2)\n"
        "  exit                                            (выход)\n"
        "Строки с пробелами берите в кавычки: add product Laptop \"MacBook Pro\" 200000 3");
}
