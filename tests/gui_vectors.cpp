#include "gui_command_line.hpp"
#include <iostream>
#include <stdexcept>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif


// Require exact Windows argument quoting, including quotes, Unicode, and trailing slashes.
int main() {
    try {
        if (quote_windows_argument(L"") != L"\"\"" ||
            quote_windows_argument(L"a b") != L"\"a b\"" ||
            quote_windows_argument(L"a\"b") != L"\"a\\\"b\"" ||
            quote_windows_argument(L"C:\\") != L"\"C:\\\\\"" ||
            quote_windows_argument(L"a\\\"b") != L"\"a\\\\\\\"b\"")
            throw std::runtime_error("Windows command-line quote mismatch");
#ifdef _WIN32
        // Shell32 supplies the independent Windows parser rather than mirroring our quoting code.
        const std::vector<std::wstring> SAMPLES = {
            L"",
            L"plain",
            L"a b",
            L"C:\\",
            L"D:\\中文 目录\\test & data.fits",
            L"a\"b",
            L"a\\\"b",
            L"tail\\\\",
            L"\t whitespace \t",
            L"--gui-cancel-event=Local\\AstroZip.GUI.{test}"};
        for (const auto &sample : SAMPLES) {
            auto command = std::wstring(L"astrozip.exe ") + quote_windows_argument(sample);
            int count = 0;
            auto parsed = CommandLineToArgvW(command.c_str(), &count);
            bool good = parsed && count == 2 && parsed[1] == sample;
            if (parsed)
                LocalFree(parsed);
            if (!good)
                throw std::runtime_error("Windows Shell32 argument round trip failed");
        }
#endif
        const std::string UTF8_TEXT = "A\xe4\xb8\xad\xe6\x96\x87\xf0\x9f\x94\xadZ";
        if (gui_utf8_prefix("\xe4") != 0 || gui_utf8_prefix("\xe4\xb8") != 0 ||
            gui_utf8_prefix("\xe4\xb8\xad") != 3 || gui_utf8_prefix("ASCII") != 5)
            throw std::runtime_error("UTF-8 tail boundary failed");
        for (size_t split = 0; split <= UTF8_TEXT.size(); ++split) {
            std::string pending = UTF8_TEXT.substr(0, split);
            auto complete = gui_utf8_prefix(pending);
            std::string rebuilt = pending.substr(0, complete);
            pending.erase(0, complete);
            pending += UTF8_TEXT.substr(split);
            if (gui_utf8_prefix(pending) != pending.size())
                throw std::runtime_error("Buffered UTF-8 did not complete");
            rebuilt += pending;
            if (rebuilt != UTF8_TEXT)
                throw std::runtime_error("UTF-8 chunks changed log bytes");
        }
        std::cout << "PASS GUI argument quoting, UTF-8 boundaries and platform parser checks\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
