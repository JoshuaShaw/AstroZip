#pragma once
#include <cstdint>
#include <stdexcept>
#include <string>
#ifdef _WIN32
#include "../gui/win_handle.hpp"
#else
#include <csignal>
#include <unistd.h>
#endif

// Adapt only cancellation transport; the engine still decides when it is safe to stop.
class JobCancellation {
#ifdef _WIN32
    WinHandle event;
    std::wstring eventName;
#endif
  public:
    void prepare(const std::wstring &name = {}) {
        reset();
#ifdef _WIN32
        if (!name.starts_with(L"Local\\AstroZip.GUI.") || name.size() > 120)
            throw std::runtime_error("Invalid cancellation event name");
        event.reset(CreateEventW(nullptr, TRUE, FALSE, name.c_str()));
        if (!event || GetLastError() == ERROR_ALREADY_EXISTS) {
            event.reset();
            throw std::runtime_error("Cannot create a unique Windows cancellation event");
        }
        eventName = name;
#else
        (void)name;
#endif
    }
    std::wstring argument() const {
#ifdef _WIN32
        return L"--gui-cancel-event=" + eventName;
#else
        return {};
#endif
    }
    bool request(std::int64_t processId) {
#ifdef _WIN32
        (void)processId;
        return event && SetEvent(event.get());
#else
        return processId > 0 && ::kill(static_cast<pid_t>(processId), SIGINT) == 0;
#endif
    }
    void reset() {
#ifdef _WIN32
        event.reset();
        eventName.clear();
#endif
    }
};
