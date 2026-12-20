#pragma once
#include "metrics.hpp"

// The current thread's optional file counters; background codec jobs install their own scope.
inline thread_local Metrics *g_metrics = nullptr;


// Return elapsed steady-clock nanoseconds for instrumentation.
inline U elapsed_ns(std::chrono::steady_clock::time_point start) {
    return U(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() -
                                                                  start)
                 .count());
}


// Format exact integer byte counts, rounding only their human-readable representation.
// No capacity or allocation value is converted to floating point.
inline string format_size(U bytes, string suffix = "") {
    // Binary suffixes shared by all capacity messages.
    static constexpr const char *SIZE_UNITS[] = {"B", "K", "M", "G", "T", "P", "E"};
    U divisor = 1;
    unsigned unit = 0;

    if (bytes == 0)
        return "0 B" + suffix;

    while (bytes / divisor >= 1024 && unit < 6) {
        divisor *= 1024;
        ++unit;
    }

    U whole = bytes / divisor;
    U remainder = bytes % divisor;
    string digits;

    if (whole < 10) {
        // The largest divisor is 2^60, so multiplying its remainder by ten is safe.
        U tenths = whole * 10 + remainder * 10 / divisor;
        U tail = remainder * 10 % divisor;

        if (tail >= divisor / 2 && tail != 0)
            ++tenths;

        if (tenths >= 100)
            digits = std::to_string(tenths / 10);
        else
            digits = std::to_string(tenths / 10) + "." + std::to_string(tenths % 10);
    } else {
        U step = 1;

        for (U remaining = whole; remaining >= 100; remaining /= 10)
            step *= 10;

        U rounded = whole / step;

        if (step == 1) {
            if (remainder >= divisor / 2 && remainder != 0)
                ++rounded;
        } else if (whole % step >= step / 2) {
            ++rounded;
        }

        digits = std::to_string(rounded * step);
    }

    return digits + " " + SIZE_UNITS[unit] + suffix;
}


// Format measured throughput separately from exact capacities.
// Conversion to double is intentional here: rate and elapsed time are approximate display values.
inline string format_rate(U bytes, double seconds) {
    // Binary suffixes for measured bytes per second.
    static constexpr const char *RATE_UNITS[] = {"B", "K", "M", "G", "T", "P", "E"};

    if (!(seconds > 0) || !std::isfinite(seconds))
        return "unknown";

    if (bytes == 0)
        return "0 B/s";

    double value = static_cast<double>(bytes) / seconds;

    if (!std::isfinite(value))
        return "unknown";

    unsigned unit = 0;

    while (value >= 1024 && unit < 6) {
        value /= 1024;
        ++unit;
    }

    std::ostringstream stream;

    if (value >= 1 && value < 1024) {
        double step = value >= 1000 ? 100.0 : value >= 100 ? 10.0 : value >= 10 ? 1.0 : 0.1;
        value = std::round(value / step) * step;
        int decimals = value < 10 ? 1 : 0;
        stream << std::fixed << std::setprecision(decimals) << value;
    } else {
        // Scientific notation keeps unusually small or large rates bounded and readable.
        stream << std::scientific << std::setprecision(1) << value;
    }

    stream << " " << RATE_UNITS[unit] << "/s";
    return stream.str();
}
