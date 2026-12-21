#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shobjidl.h>
#include <atomic>
#include <new>
#include <string>
#include <filesystem>
#include "gui_command_line.hpp"

// Module identity and live COM objects govern DLL lifetime; never perform codec work here.
inline HINSTANCE g_shell_module = nullptr;
inline std::atomic<long> g_shell_objects{0};
// Stable command class identity shared with the package manifest.
inline constexpr GUID SHELL_CLASS_ID = {
    0x27be398a, 0x45ab, 0x4a35, {0x9d, 0xb5, 0xb8, 0x47, 0x92, 0xda, 0xe8, 0x19}};

// Return a COM-owned string using the task allocator.
inline HRESULT shell_string(const std::wstring &text, PWSTR *output) {
    if (!output)
        return E_POINTER;
    *output = static_cast<PWSTR>(CoTaskMemAlloc((text.size() + 1) * sizeof(wchar_t)));
    if (!*output)
        return E_OUTOFMEMORY;
    memcpy(*output, text.c_str(), (text.size() + 1) * sizeof(wchar_t));
    return S_OK;
}

// Locate the GUI beside this DLL without consulting PATH or the selected directory.
inline std::filesystem::path shell_gui_path() {
    wchar_t buffer[32768]{};
    DWORD length = GetModuleFileNameW(g_shell_module, buffer, 32768);
    if (!length || length >= 32768)
        throw std::runtime_error("Cannot locate AstroZip shell module");
    return std::filesystem::path(buffer).parent_path() / L"astrozip_gui.exe";
}

// Construct a submenu action; zero is the parent and one through four are the children.
HRESULT create_shell_command(unsigned action, REFIID interface_id, void **output);
