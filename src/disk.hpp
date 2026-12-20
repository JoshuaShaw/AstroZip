#pragma once
#include "path_checks.hpp"

struct Disk {
    Path path;
    U worst = 0, release = 0, net = 0, peak = 0, credit = 0;
    // Conservative concurrent peak: retained positive growth plus the largest in-flight credits.
    U positive_growth = 0;
    std::vector<U> transient_credits;
};
