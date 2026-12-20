#pragma once
#include "archive_metadata.hpp"

struct Verified {
    Meta meta;
    Hash prefix;
    int level;
};
