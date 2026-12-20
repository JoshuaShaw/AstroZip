#pragma once
#include "archive_dependencies.hpp"

struct Meta {
    B header, footer, attributes;
    U size, idx, count, end;
    int type;
};
