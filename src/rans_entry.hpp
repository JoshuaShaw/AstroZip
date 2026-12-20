#pragma once
#include "base.hpp"
namespace azrans {
    // Start slot and frequency for one entropy symbol.
    struct Entry {
        uint32_t start = 0, freq = 0;
    };
} // namespace azrans
