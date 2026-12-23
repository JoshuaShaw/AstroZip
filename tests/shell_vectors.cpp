#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shobjidl.h>
#include <iostream>
#include <stdexcept>

// Fail the test with one concise diagnostic while retaining a failing process exit code.
void require_shell(bool valid, const char *message) {
    if (!valid)
        throw std::runtime_error(message);
}

// Load the real COM DLL and verify its six-item flyout and reference-counted lifetime.
int wmain(int count, wchar_t **arguments) {
    if (count != 2)
        return 1;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    HMODULE module = LoadLibraryW(arguments[1]);
    try {
        require_shell(module != nullptr, "LoadLibrary failed");
        using FactoryFunction = HRESULT(WINAPI *)(REFCLSID, REFIID, void **);
        using UnloadFunction = HRESULT(WINAPI *)();
        auto factory_function =
            reinterpret_cast<FactoryFunction>(GetProcAddress(module, "DllGetClassObject"));
        auto can_unload =
            reinterpret_cast<UnloadFunction>(GetProcAddress(module, "DllCanUnloadNow"));
        require_shell(factory_function && can_unload, "COM exports missing");
        require_shell(can_unload() == S_OK, "Initial module reference leak");
        const GUID class_id = {
            0x27be398a, 0x45ab, 0x4a35, {0x9d, 0xb5, 0xb8, 0x47, 0x92, 0xda, 0xe8, 0x19}};
        IClassFactory *factory = nullptr;
        require_shell(SUCCEEDED(factory_function(class_id, IID_IClassFactory,
                                                 reinterpret_cast<void **>(&factory))),
                      "Factory construction failed");
        IExplorerCommand *root = nullptr;
        require_shell(SUCCEEDED(factory->CreateInstance(nullptr, IID_IExplorerCommand,
                                                        reinterpret_cast<void **>(&root))),
                      "Root command failed");
        factory->Release();
        EXPCMDFLAGS flags{};
        require_shell(SUCCEEDED(root->GetFlags(&flags)) && flags == ECF_HASSUBCOMMANDS,
                      "Parent must be a flyout");
        PWSTR title = nullptr;
        require_shell(SUCCEEDED(root->GetTitle(nullptr, &title)) &&
                          std::wstring(title) == L"AstroZip",
                      "Root title mismatch");
        CoTaskMemFree(title);
        IEnumExplorerCommand *enumerator = nullptr;
        require_shell(SUCCEEDED(root->EnumSubCommands(&enumerator)), "Missing submenu");
        root->Release();
        IExplorerCommand *commands[6]{};
        ULONG fetched = 0;
        require_shell(enumerator->Next(6, commands, &fetched) == S_OK && fetched == 6,
                      "Expected exactly six actions");
        const wchar_t *titles[] = {L"Compress...", L"Decompress...", L"Compress and start",
                                   L"Decompress and start", L"Verify & delete .az files...", L"Verify & delete original files..."};
        for (unsigned index = 0; index < 6; ++index) {
            title = nullptr;
            require_shell(SUCCEEDED(commands[index]->GetTitle(nullptr, &title)) &&
                              std::wstring(title) == titles[index],
                          "Child title mismatch");
            CoTaskMemFree(title);
            require_shell(SUCCEEDED(commands[index]->GetFlags(&flags)) && flags == ECF_DEFAULT,
                          "Child cannot be a flyout");
            require_shell(commands[index]->Invoke(nullptr, nullptr) == E_INVALIDARG,
                          "Missing input must not launch GUI");
            commands[index]->Release();
        }
        IExplorerCommand *extra = nullptr;
        require_shell(enumerator->Next(1, &extra, &fetched) == S_FALSE && fetched == 0,
                      "Unexpected seventh item");
        require_shell(enumerator->Reset() == S_OK && enumerator->Skip(2) == S_OK,
                      "Enumeration reset/skip failed");
        IEnumExplorerCommand *clone = nullptr;
        require_shell(SUCCEEDED(enumerator->Clone(&clone)), "Clone failed");
        require_shell(clone->Next(1, &extra, &fetched) == S_OK && fetched == 1,
                      "Clone position failed");
        title = nullptr;
        require_shell(SUCCEEDED(extra->GetTitle(nullptr, &title)) &&
                          std::wstring(title) == titles[2],
                      "Clone title mismatch");
        CoTaskMemFree(title);
        extra->Release();
        clone->Release();
        enumerator->Release();
        require_shell(can_unload() == S_OK, "COM module reference leak");
        FreeLibrary(module);
        CoUninitialize();
        std::cout << "PASS Explorer flyout, six commands, COM enumeration and lifetime\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        // Keep the DLL loaded on failure: outstanding COM objects may still refer to it.
        CoUninitialize();
        return 1;
    }
}
