#pragma once
#include "shell_state.hpp"

// Enumerate the six fixed actions without loading files or executing conversions.
class ShellEnumerator final : public IEnumExplorerCommand {
    std::atomic<ULONG> references{1};
    ULONG position = 0;

  public:
    // Track module usage while an Explorer enumerator is alive.
    explicit ShellEnumerator(ULONG index = 0) : position(index) {
        ++g_shell_objects;
    }
    // Release module usage after the final COM reference.
    ~ShellEnumerator() {
        --g_shell_objects;
    }
    // Expose only IUnknown and the documented enumerator interface.
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **output) override {
        if (!output)
            return E_POINTER;
        *output = nullptr;
        if (id != IID_IUnknown && id != IID_IEnumExplorerCommand)
            return E_NOINTERFACE;
        *output = static_cast<IEnumExplorerCommand *>(this);
        AddRef();
        return S_OK;
    }
    // Increment the COM reference count.
    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++references;
    }
    // Dispose of the object on its last reference.
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG remaining = --references;
        if (!remaining)
            delete this;
        return remaining;
    }
    // Return up to the requested number of freshly referenced child commands.
    HRESULT STDMETHODCALLTYPE Next(ULONG requested, IExplorerCommand **items,
                                   ULONG *fetched) override {
        if (!items || (!fetched && requested != 1))
            return E_POINTER;
        ULONG count = 0;
        if (fetched)
            *fetched = 0;
        while (count < requested && position < GUI_SHELL_ACTION_COUNT) {
            HRESULT result = create_shell_command(position + 1, IID_IExplorerCommand,
                                                  reinterpret_cast<void **>(&items[count]));
            if (FAILED(result)) {
                if (fetched)
                    *fetched = count;
                return result;
            }
            ++position;
            ++count;
        }
        if (fetched)
            *fetched = count;
        return count == requested ? S_OK : S_FALSE;
    }
    // Advance without constructing unused command objects.
    HRESULT STDMETHODCALLTYPE Skip(ULONG count) override {
        ULONG remaining = GUI_SHELL_ACTION_COUNT - position;
        position += count < remaining ? count : remaining;
        return count <= remaining ? S_OK : S_FALSE;
    }
    // Restart enumeration at the first action.
    HRESULT STDMETHODCALLTYPE Reset() override {
        position = 0;
        return S_OK;
    }
    // Copy the current enumeration position into an independent object.
    HRESULT STDMETHODCALLTYPE Clone(IEnumExplorerCommand **output) override {
        if (!output)
            return E_POINTER;
        *output = new (std::nothrow) ShellEnumerator(position);
        return *output ? S_OK : E_OUTOFMEMORY;
    }
};
