#pragma once
#include "command_line.hpp"

struct Task {
    Path raw, az;
    State rs{}, as{};
    bool pair = false, ready = false;
    Plan plan{};
    U estimate = 0;
    std::shared_ptr<Metrics> metrics = std::make_shared<Metrics>();
};
