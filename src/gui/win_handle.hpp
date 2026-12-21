#pragma once
#include <windows.h>
#include <utility>


// Own a single Win32 kernel handle, including empty and INVALID_HANDLE_VALUE states.
class WinHandle {
    HANDLE handle = nullptr;

  public:
    // Adopt a handle without duplicating it.
    explicit WinHandle(HANDLE value = nullptr) : handle(value) {
    }


    // Transfer ownership from another handle wrapper.
    WinHandle(WinHandle &&other) noexcept : handle(std::exchange(other.handle, nullptr)) {
    }


    // Replace this handle by taking ownership from another wrapper.
    WinHandle &operator=(WinHandle &&other) noexcept {
        if (this != &other)
            reset(std::exchange(other.handle, nullptr));
        return *this;
    }

    WinHandle(const WinHandle &) = delete;
    WinHandle &operator=(const WinHandle &) = delete;


    // Close any owned kernel handle.
    ~WinHandle() {
        reset();
    }


    // Return the borrowed handle for a Win32 call.
    HANDLE get() const {
        return handle;
    }


    // Close the old handle and adopt an optional replacement.
    void reset(HANDLE value = nullptr) {
        if (handle && handle != INVALID_HANDLE_VALUE)
            CloseHandle(handle);
        handle = value;
    }


    // Report whether this wrapper owns a usable handle.
    explicit operator bool() const {
        return handle && handle != INVALID_HANDLE_VALUE;
    }
};
