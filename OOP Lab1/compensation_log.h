#pragma once
#include <functional>
#include <string>
#include <vector>
#include "types.h"

// Журнал компенсирующих действий (откат "сагой"). Посредник добавляет сюда обратное действие
// после каждого успешного шага и, если один из следующих шагов сорвался, выполняет их в обратном порядке.
// Каждое действие возвращает OperationResult, поэтому неоткаченные шаги не теряются.
class CompensationLog {
private:
    struct Step {
        std::string description;
        std::function<OperationResult()> action;
    };
    std::vector<Step> steps_;

public:
    void add(const std::string& description, std::function<OperationResult()> action);
    size_t size() const;
    void clear(); // шаги больше не нужны (операция завершилась успешно)

    // Выполняет все шаги от последнего к первому и очищает журнал. Исключений не выбрасывает.
    // Если откатились все - SUCCESS; иначе FAILED_OTHER, в message перечислены неоткаченные шаги.
    OperationResult run_all();
};
