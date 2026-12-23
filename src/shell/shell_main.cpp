#include "shell_class_factory.hpp"

// Create either the flyout or an internal child using normal COM ownership.
HRESULT create_shell_command(unsigned action, REFIID interface_id, void **output) {
    if (!output)
        return E_POINTER;
    *output = nullptr;
    if (action > GUI_SHELL_ACTION_COUNT)
        return E_INVALIDARG;
    auto command = new (std::nothrow) ShellCommand(action);
    if (!command)
        return E_OUTOFMEMORY;
    HRESULT result = command->QueryInterface(interface_id, output);
    command->Release();
    return result;
}

// Capture only the DLL instance; do not initialize COM or launch processes under loader lock.
BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH)
        g_shell_module = instance;
    return TRUE;
}

// Supply the root command factory for the package's declared CLSID.
extern "C" HRESULT WINAPI DllGetClassObject(REFCLSID id, REFIID requested, void **output) {
    if (!output)
        return E_POINTER;
    *output = nullptr;
    if (id != SHELL_CLASS_ID)
        return CLASS_E_CLASSNOTAVAILABLE;
    auto factory = new (std::nothrow) ShellClassFactory();
    if (!factory)
        return E_OUTOFMEMORY;
    HRESULT result = factory->QueryInterface(requested, output);
    factory->Release();
    return result;
}

// Permit unloading only when no command, enumerator, factory or server lock remains.
extern "C" HRESULT WINAPI DllCanUnloadNow() {
    return g_shell_objects.load() == 0 ? S_OK : S_FALSE;
}
