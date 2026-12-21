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
        bool auto_start = !values.empty() && values.front() == L"--start";
        if (auto_start)
            values.erase(values.begin());
        if (auto_start && values.size() != 2)
            throw std::runtime_error("--start requires --compress or --decompress and a path");
        bool decompress = false;
        std::wstring path;
        if (values.size() == 1) {
            path = values[0];
            auto extension = std::filesystem::path(path).extension().wstring();
            decompress = _wcsicmp(extension.c_str(), L".az") == 0;
        } else if (values.size() == 2 &&
                   (values[0] == L"--compress" || values[0] == L"--decompress")) {
            decompress = values[0] == L"--decompress";
            path = values[1];
        } else if (!values.empty()) {
            throw std::runtime_error(
                "Usage: astrozip_gui.exe [--start] [--compress|--decompress PATH]");
        }
        GuiApplication app(instance, path, decompress, auto_start);
        status = app.run(show_command);
    } catch (const std::exception &error) {
        MessageBoxW(nullptr, gui_widen(error.what()).c_str(), L"AstroZip - error",
                    MB_OK | MB_ICONERROR);
    }
    if (SUCCEEDED(com_result))
        CoUninitialize();
    return status;
}
