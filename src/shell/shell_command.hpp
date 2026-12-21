#pragma once
#include "shell_enumerator.hpp"

// Expose an AstroZip flyout or one of its four GUI-launching actions.
class ShellCommand final : public IExplorerCommand {
    std::atomic<ULONG> references{1};
    unsigned action = 0;

  public:
    // Keep the shell DLL alive for the complete command lifetime.
    explicit ShellCommand(unsigned value) : action(value) {
        ++g_shell_objects;
    }
    // Release module usage when Explorer releases the command.
    ~ShellCommand() {
        --g_shell_objects;
    }
    // Expose the command and its base COM identity.
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **output) override {
        if (!output)
            return E_POINTER;
        *output = nullptr;
        if (id != IID_IUnknown && id != IID_IExplorerCommand)
            return E_NOINTERFACE;
        *output = static_cast<IExplorerCommand *>(this);
        AddRef();
        return S_OK;
    }
    // Retain a COM reference.
    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++references;
    }
    // Delete on final COM release.
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG remaining = --references;
        if (!remaining)
            delete this;
        return remaining;
    }
    // Supply stable user-visible names; explicit Start entries are distinct from configuration.
    HRESULT STDMETHODCALLTYPE GetTitle(IShellItemArray *, PWSTR *output) override {
        static constexpr const wchar_t *TITLES[] = {L"AstroZip", L"Compress...", L"Decompress...",
                                                    L"Compress and start", L"Decompress and start"};
        try {
            return shell_string(TITLES[action], output);
        } catch (...) {
            return E_OUTOFMEMORY;
        }
    }
    // Reuse the GUI executable's application icon.
    HRESULT STDMETHODCALLTYPE GetIcon(IShellItemArray *, PWSTR *output) override {
        try {
            return shell_string(quote_windows_argument(shell_gui_path().wstring()) + L",0", output);
        } catch (...) {
            if (output)
                *output = nullptr;
            return E_FAIL;
        }
    }
    // Omit optional tooltip text.
    HRESULT STDMETHODCALLTYPE GetToolTip(IShellItemArray *, PWSTR *output) override {
        if (!output)
            return E_POINTER;
        *output = nullptr;
        return E_NOTIMPL;
    }
    // Give each child a stable distinct canonical identity.
    HRESULT STDMETHODCALLTYPE GetCanonicalName(GUID *output) override {
        if (!output)
            return E_POINTER;
        *output = SHELL_CLASS_ID;
        output->Data1 += action;
        return S_OK;
    }
    // Keep all four actions visible and require one filesystem item per invocation.
    HRESULT STDMETHODCALLTYPE GetState(IShellItemArray *items, BOOL, EXPCMDSTATE *output) override {
        if (!output)
            return E_POINTER;
        *output = ECS_DISABLED;
        if (!items)
            return S_OK;
        DWORD count = 0;
        if (FAILED(items->GetCount(&count)) || count != 1)
            return S_OK;
        IShellItem *item = nullptr;
        if (FAILED(items->GetItemAt(0, &item)))
            return S_OK;
        SFGAOF attributes = 0;
        HRESULT result = item->GetAttributes(SFGAO_FILESYSTEM | SFGAO_FOLDER, &attributes);
        item->Release();
        if (SUCCEEDED(result) && (attributes & SFGAO_FILESYSTEM))
            *output = ECS_ENABLED;
        return S_OK;
    }
    // Launch the adjacent GUI directly with quoted Unicode arguments; never process data in
    // Explorer.
    HRESULT STDMETHODCALLTYPE Invoke(IShellItemArray *items, IBindCtx *) override {
        if (!action || !items)
            return E_INVALIDARG;
        DWORD count = 0;
        if (FAILED(items->GetCount(&count)) || count != 1)
            return E_INVALIDARG;
        IShellItem *item = nullptr;
        HRESULT result = items->GetItemAt(0, &item);
        if (FAILED(result))
            return result;
        PWSTR path = nullptr;
        result = item->GetDisplayName(SIGDN_FILESYSPATH, &path);
        item->Release();
        if (FAILED(result))
            return result;
        try {
            auto executable = shell_gui_path();
            std::wstring command = quote_windows_argument(executable.wstring());
            if (action >= 3)
                command += L" --start";
            command += (action == 2 || action == 4) ? L" --decompress " : L" --compress ";
            command += quote_windows_argument(path);
            CoTaskMemFree(path);
            path = nullptr;
            STARTUPINFOW startup{};
            startup.cb = sizeof(startup);
            PROCESS_INFORMATION launched{};
            if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE, 0,
                                nullptr, executable.parent_path().c_str(), &startup, &launched))
                return HRESULT_FROM_WIN32(GetLastError());
            CloseHandle(launched.hThread);
            CloseHandle(launched.hProcess);
            return S_OK;
        } catch (...) {
            CoTaskMemFree(path);
            return E_FAIL;
        }
    }
    // Always render the parent as a collapsed flyout rather than a runnable command.
    HRESULT STDMETHODCALLTYPE GetFlags(EXPCMDFLAGS *output) override {
        if (!output)
            return E_POINTER;
        *output = action ? ECF_DEFAULT : ECF_HASSUBCOMMANDS;
        return S_OK;
    }
    // Enumerate exactly four children for the parent only.
    HRESULT STDMETHODCALLTYPE EnumSubCommands(IEnumExplorerCommand **output) override {
        if (!output)
            return E_POINTER;
        *output = nullptr;
        if (action)
            return E_NOTIMPL;
        *output = new (std::nothrow) ShellEnumerator();
        return *output ? S_OK : E_OUTOFMEMORY;
    }
};
