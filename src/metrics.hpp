#pragma once
#include "read_metrics.hpp"

struct Metrics {
    std::atomic<U> read_ns{0}, decode_ns{0}, encode_ns{0}, write_ns{0}, sync_ns{0}, readback_ns{0},
        check_ns{0};
    // Detailed counters are enabled only by --profile; readback has a separate set.
    bool diagnostics = false;
    std::array<ReadMetrics, 5> source_reads{}, readback_reads{};
    // Decoder service can overlap; queue delay and consumer wait are distinct measurements.
    std::atomic<U> queue_ns{0}, consumer_wait_ns{0}, consumer_calls{0};
    // Compression's mandatory Full verification wall time overlaps its decoder service time.
    std::atomic<U> full_verify_ns{0};
    std::atomic<bool> verifying{false};
    std::atomic<U> read_bytes{0}, write_bytes{0}, blocks{0};
    std::atomic<int> phase{0};
    std::atomic<bool> readback{false}, active{false};
};
