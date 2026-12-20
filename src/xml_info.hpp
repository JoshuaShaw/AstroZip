#pragma once
#include "simple_format_parsers.hpp"

struct XmlInfo {
    bool root = false, image = false, compressed = false, external = false, invalid = false;
    U off = 0, n = 0, total = 0, min_offset = 0;
    int w = 1;
    bool fp = false, big = false;
};
