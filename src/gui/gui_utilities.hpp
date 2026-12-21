#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "gui_command_line.hpp"
#include <algorithm>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>


// Report a Win32 failure with its numeric system error for the GUI log.
inline void require_windows(bool good, const char *operation) {
    if (!good)
        throw std::runtime_error(std::string(operation) + " (Windows error " +
                                 std::to_string(GetLastError()) + ")");
}


// Resolve the executing GUI image without depending on PATH or the working directory.
inline std::filesystem::path gui_executable_path() {
    std::vector<wchar_t> buffer(32768);
    DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    require_windows(length != 0 && length < buffer.size(), "GetModuleFileNameW");
    return std::filesystem::path(std::wstring(buffer.data(), length));
}


// Convert UTF-8 diagnostics to UTF-16 without interpreting them as commands.
inline std::wstring gui_widen(std::string_view value) {
    if (value.empty())
        return {};
    int count =
        MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0);
    require_windows(count > 0, "MultiByteToWideChar");
    std::wstring result(static_cast<size_t>(count), L'\0');
    require_windows(MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()),
                                        result.data(), count) == count,
                    "MultiByteToWideChar");
    return result;
}


// Read a window's text into a dynamically sized UTF-16 string.
inline std::wstring gui_window_text(HWND control) {
    int length = GetWindowTextLengthW(control);
    std::wstring value(static_cast<size_t>(length) + 1, L'\0');
    int copied = GetWindowTextW(control, value.data(), length + 1);
    value.resize(static_cast<size_t>(std::max(0, copied)));
    return value;
}
