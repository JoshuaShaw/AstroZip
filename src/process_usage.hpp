#pragma once
#include "common_types.hpp"
#ifndef _WIN32
#include <sys/resource.h>
#endif


// Return approximate process user+kernel CPU seconds for diagnostics, not byte-size calculations.
std::optional<double> process_cpu_seconds() {
#ifdef _WIN32
    FILETIME created{}, exited{}, kernel{}, user{};
    if (!GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user))
        return {};
    U kernel_ticks = (U(kernel.dwHighDateTime) << 32) | kernel.dwLowDateTime;
    U user_ticks = (U(user.dwHighDateTime) << 32) | user.dwLowDateTime;
    return static_cast<double>(kernel_ticks) * 1e-7 + static_cast<double>(user_ticks) * 1e-7;
#else
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) != 0)
        return {};
    return static_cast<double>(usage.ru_utime.tv_sec) + static_cast<double>(usage.ru_stime.tv_sec) +
           (static_cast<double>(usage.ru_utime.tv_usec) +
            static_cast<double>(usage.ru_stime.tv_usec)) /
               1e6;
#endif
}
