#include "set_logger_handler.h"
#include "shop_facade.h"

std::optional<OperationResult> SetLoggerHandler::handle(const std::vector<std::string>& tokens) {
    if (!starts_with(tokens, "set_logger")) return pass_to_next(tokens);
    if (tokens.size() < 2) {
        return usage_error("set_logger console | set_logger file <имя файла> | set_logger null");
    }

    const std::string& type = tokens[1];
    std::string file_path;
    if (type == "file") {
        if (tokens.size() != 3) return usage_error("set_logger file <имя файла>");
        file_path = tokens[2];
    }
    else if (tokens.size() != 2) {
        return usage_error("set_logger console | set_logger null");
    }

    return facade_.set_logger(type, file_path);
}
