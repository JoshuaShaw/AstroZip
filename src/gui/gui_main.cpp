#include "gui_application.hpp"
#include <shellapi.h>


// Open a chosen operation; only an explicit --start request begins conversion automatically.
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show_command) {
    HRESULT com_result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    int status = 1;
    try {
        require_windows(SUCCEEDED(com_result), "CoInitializeEx");
        INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES};
        require_windows(InitCommonControlsEx(&controls) != FALSE, "InitCommonControlsEx");
        int count = 0;
        auto arguments = CommandLineToArgvW(GetCommandLineW(), &count);
        require_windows(arguments != nullptr, "CommandLineToArgvW");
        std::vector<std::wstring> values(arguments + 1, arguments + count);
        LocalFree(arguments);
        auto options = gui_parse_arguments(std::move(values));
        GuiApplication app(instance, options.path, options.operation, options.auto_start);
        status = app.run(show_command);
    } catch (const std::exception &error) {
        MessageBoxW(nullptr, gui_widen(error.what()).c_str(), L"AstroZip - error",
                    MB_OK | MB_ICONERROR);
    }
    if (SUCCEEDED(com_result))
        CoUninitialize();
    return status;
}
