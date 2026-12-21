#pragma once
#include "gui_utilities.hpp"
#include "gui_command_line.hpp"
#include <shellapi.h>
#include <shlobj.h>


// Write one per-user registry string while preserving unrelated application settings.
inline void shell_set_string(const std::wstring &key, const wchar_t *name,
                             const std::wstring &value) {
    HKEY handle = nullptr;
    LSTATUS status = RegCreateKeyExW(HKEY_CURRENT_USER, key.c_str(), 0, nullptr, 0, KEY_SET_VALUE,
                                     nullptr, &handle, nullptr);
    if (status != ERROR_SUCCESS)
        throw std::runtime_error("Cannot create per-user menu key: " + std::to_string(status));
    status = RegSetValueExW(handle, name, 0, REG_SZ, reinterpret_cast<const BYTE *>(value.c_str()),
                            static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(handle);
    if (status != ERROR_SUCCESS)
        throw std::runtime_error("Cannot write menu key: " + std::to_string(status));
}


// Register or remove only AstroZip-owned traditional single-selection shell verbs.
inline void register_shell_menu(bool install) {
    // File families handled by the existing CLI; .az is only a decompression verb.
    static constexpr const wchar_t *EXTENSIONS[] = {L".fits", L".fit", L".fts",  L".ser", L".avi",
                                                    L".xisf", L".tif", L".tiff", L".az"};
    std::wstring executable = gui_executable_path().wstring();
    std::wstring quoted = quote_windows_argument(executable);
    std::vector<std::pair<std::wstring, bool>> entries;
    for (auto extension : EXTENSIONS) {
        bool decompress = std::wstring_view(extension) == L".az";
        entries.emplace_back(L"Software\\Classes\\SystemFileAssociations\\" +
                                 std::wstring(extension) + L"\\shell\\AstroZip." +
                                 (decompress ? L"Decompress" : L"Compress"),
                             decompress);
    }
    entries.emplace_back(L"Software\\Classes\\Directory\\shell\\AstroZip.Compress", false);
    entries.emplace_back(L"Software\\Classes\\Directory\\shell\\AstroZip.Decompress", true);
    for (const auto &[key, decompress] : entries) {
        std::wstring command =
            quoted + (decompress ? L" --decompress \"%1\"" : L" --compress \"%1\"");
        if (install) {
            shell_set_string(key, L"AstroZipOwner", executable);
            shell_set_string(key, L"MUIVerb",
                             decompress ? L"AstroZip: Decompress..." : L"AstroZip: Compress...");
            shell_set_string(key, L"Icon", quoted + L",0");
            shell_set_string(key, L"MultiSelectModel", L"Single");
            shell_set_string(key + L"\\command", nullptr, command);
        } else {
            wchar_t owner[32768]{};
            DWORD size = sizeof(owner);
            LSTATUS status = RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"AstroZipOwner",
                                          RRF_RT_REG_SZ, nullptr, owner, &size);
            if (status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND)
                continue;
            if (status != ERROR_SUCCESS || _wcsicmp(owner, executable.c_str()) != 0)
                throw std::runtime_error(
                    "Menu is owned by another AstroZip location; remove it there.");
            status = RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str());
            if (status != ERROR_SUCCESS)
                throw std::runtime_error("Cannot remove menu key: " + std::to_string(status));
        }
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}
