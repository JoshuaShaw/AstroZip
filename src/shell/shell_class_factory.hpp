#pragma once
#include "shell_command.hpp"

// Create the single public Explorer-command COM class without registry self-registration.
class ShellClassFactory final : public IClassFactory {
    std::atomic<ULONG> references{1};

  public:
    // Track lifetime of the factory itself.
    ShellClassFactory() {
        ++g_shell_objects;
    }
    // Release module usage when the factory is destroyed.
    ~ShellClassFactory() {
        --g_shell_objects;
    }
    // Expose the factory and its IUnknown identity.
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void **output) override {
        if (!output)
            return E_POINTER;
        *output = nullptr;
        if (id != IID_IUnknown && id != IID_IClassFactory)
            return E_NOINTERFACE;
        *output = static_cast<IClassFactory *>(this);
        AddRef();
        return S_OK;
    }
    // Retain the factory.
    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++references;
    }
    // Release the factory on its last reference.
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG remaining = --references;
        if (!remaining)
            delete this;
        return remaining;
    }
    // Construct the root command without supporting aggregation.
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown *outer, REFIID id, void **output) override {
        if (!output)
            return E_POINTER;
        *output = nullptr;
        if (outer)
            return CLASS_E_NOAGGREGATION;
        return create_shell_command(0, id, output);
    }
    // Honor COM's explicit server-lifetime locks.
    HRESULT STDMETHODCALLTYPE LockServer(BOOL lock) override {
        if (lock)
            ++g_shell_objects;
        else
            --g_shell_objects;
        return S_OK;
    }
};
