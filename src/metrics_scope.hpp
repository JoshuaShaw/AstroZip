#pragma once
#include "base.hpp"
// Temporarily bind a metrics object to this thread and restore the previous binding.
struct MetricsScope {
    Metrics *previous;


    // Bind per-file counters to this thread while preserving the previous binding.
    explicit MetricsScope(Metrics *metrics) : previous(g_metrics) {
        g_metrics = metrics;
    }


    // Release owned resources when this scope ends.
    ~MetricsScope() {
        g_metrics = previous;
    }
};
