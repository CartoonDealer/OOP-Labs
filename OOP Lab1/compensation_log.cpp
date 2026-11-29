#include "compensation_log.h"
#include <exception>

void CompensationLog::add(const std::string& description, std::function<OperationResult()> action) {
    steps_.push_back({ description, std::move(action) });
}

size_t CompensationLog::size() const { return steps_.size(); }

void CompensationLog::clear() { steps_.clear(); }

OperationResult CompensationLog::run_all() {
    std::string failures;
    size_t succeeded = 0;

    for (auto it = steps_.rbegin(); it != steps_.rend(); ++it) {
        OperationResult result;
        try {
            result = it->action();
        }
        catch (const std::exception& e) {
            result = OperationResult::failure(OperationStatus::FAILED_OTHER, std::string("исключение: ") + e.what());
        }
        catch (...) {
            result = OperationResult::failure(OperationStatus::FAILED_OTHER, "неизвестное исключение");
        }

        if (result.is_success()) ++succeeded;
        else failures += "\n    - " + it->description + ": " + result.message;
        // Продолжаем откат дальше, даже если шаг не удался: откатываем максимум возможного
    }
    steps_.clear();

    if (failures.empty()) return OperationResult::success("Откачено шагов: " + std::to_string(succeeded));
    return OperationResult::failure(OperationStatus::FAILED_OTHER, failures);
}
