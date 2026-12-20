#pragma once
#include "temp.hpp"


// Write checked output bytes and record per-file write service time.
void write_bytes(std::ostream &o, View b) {
    auto started = std::chrono::steady_clock::now();

    if (g_metrics)
        g_metrics->phase = 3;

    o.write((const char *)b.data(), b.size());

    if (g_metrics) {
        g_metrics->write_ns += elapsed_ns(started);
        g_metrics->write_bytes += b.size();
    }

    check(bool(o), "Output write failed", errno == ENOSPC ? 4 : 7);
}


// Close checked output and measure its durability synchronization.
void finish(std::ofstream &o, const Path &p) {
    o.close();
    check(bool(o), "Output close failed", 7);

    auto started = std::chrono::steady_clock::now();

    if (g_metrics)
        g_metrics->phase = 4;

    sync_file(p);

    if (g_metrics)
        g_metrics->sync_ns += elapsed_ns(started);
}
