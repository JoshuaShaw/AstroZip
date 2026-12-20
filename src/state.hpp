#pragma once
#include "platform_dependencies.hpp"

struct State {
    U size, volume, id, high = 0;
    int64_t modified = 0, birth = 0;
    unsigned mode = 0, attr = 0, valid = 2, os = 0;


    // Compare all recorded identity and metadata fields.
    // Compare every stored identity and metadata field.
    bool operator==(const State &) const = default;


    // Report whether recorded attributes forbid deleting this source.
    bool readonly() const {
        return (attr & 1) || ((valid & 4) && !(mode & 0222));
    }
};
