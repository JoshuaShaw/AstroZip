#pragma once
#ifdef _WIN32
#include "failure.hpp"


// Own a GUI cancellation event without adding threads or weakening SIGINT cancellation.
class GuiCancelEvent {
    HANDLE handle = nullptr;

  public:
    // Remove the Windows-only IPC option and open its per-session named event.
    explicit GuiCancelEvent(std::vector<Path> &arguments) {
        std::wstring selected_name;
        for (auto iterator = arguments.begin(); iterator != arguments.end();) {
            auto value = iterator->native();
            if (!value.starts_with(L"--gui-cancel-event=")) {
                ++iterator;
                continue;
            }
            auto event_name = value.substr(19);
            if (!selected_name.empty() || !event_name.starts_with(L"Local\\AstroZip.GUI.") ||
                event_name.size() > 120)
                throw Failure("Invalid GUI cancellation event", 1);
            selected_name = std::move(event_name);
            iterator = arguments.erase(iterator);
        }
        if (!selected_name.empty()) {
            handle = OpenEventW(SYNCHRONIZE, FALSE, selected_name.c_str());
            if (!handle)
                throw Failure("Cannot open GUI cancellation event", 7);
            g_gui_cancel_event = handle;
        }
    }

    GuiCancelEvent(const GuiCancelEvent &) = delete;
    GuiCancelEvent &operator=(const GuiCancelEvent &) = delete;


    // Release the event after all codec workers have left the execution scope.
    ~GuiCancelEvent() {
        g_gui_cancel_event = nullptr;
        if (handle)
            CloseHandle(handle);
    }
};
#endif
