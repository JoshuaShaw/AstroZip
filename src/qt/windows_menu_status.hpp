#pragma once
#ifdef _WIN32
#include <windows.h>
#include <appmodel.h>
#include <vector>

struct WindowsMenuStatus {
    bool known = false;
    bool installed = false;
    LONG error = ERROR_SUCCESS;
};

// Read the current user's package registration without launching PowerShell or changing it.
inline WindowsMenuStatus windows_menu_status() {
    // These are the identity fields in packaging/windows/AppxManifest.xml.
    wchar_t name[] = L"AstroZip.Shell";
    wchar_t publisher[] = L"CN=AstroZip Local Shell";
    PACKAGE_ID identity{};
    identity.name = name;
    identity.publisher = publisher;
    UINT32 length = 0;
    LONG result = PackageFamilyNameFromId(&identity, &length, nullptr);
    if (result != ERROR_INSUFFICIENT_BUFFER || !length) return {false, false, result};
    std::vector<wchar_t> family(length);
    result = PackageFamilyNameFromId(&identity, &length, family.data());
    if (result != ERROR_SUCCESS) return {false, false, result};
    UINT32 count = 0;
    UINT32 bufferLength = 0;
    result = FindPackagesByPackageFamily(family.data(), PACKAGE_FILTER_HEAD, &count, nullptr,
                                         &bufferLength, nullptr, nullptr);
    if (result == ERROR_SUCCESS || result == ERROR_INSUFFICIENT_BUFFER)
        return {true, count != 0, ERROR_SUCCESS};
    return {false, false, result};
}
#endif
