#pragma once
#include "hash_utilities.hpp"

// Reader service counters owned by the file control thread, reported after completion.
struct ReadMetrics {
    U calls = 0, bytes = 0, seek_calls = 0;
    U allocation_ns = 0, seek_ns = 0, io_ns = 0;
    U slowest_ns = 0, slowest_offset = 0, slowest_bytes = 0;
};
