#pragma once
#include "codec_dependencies.hpp"

struct Mode {
    int w = 1;
    bool big = false, integer = false, store = false;
    U columns = 0;
};
