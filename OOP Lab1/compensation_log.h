#pragma once
#include <functional>
#include <string>
#include <vector>
#include "types.h"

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
    void clear();

    OperationResult run_all();
};
