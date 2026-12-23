#include "gui_command_line.hpp"
#include "gui_cleanup_summary.hpp"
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
        const std::wstring INPUT_PATH = L"D:\\中文 目录\\sample.ser";
        const std::vector<std::wstring> OPTIONS = {
            L"--compress", L"--decompress", L"--compress", L"--decompress",
            L"--clean=compressed", L"--clean=original"};
        const unsigned OPERATIONS[] = {0, 1, 0, 1, 2, 3};
        for (unsigned action = 1; action <= GUI_SHELL_ACTION_COUNT; ++action) {
            bool start = action == 3 || action == 4;
            std::vector<std::wstring> values;
            if (start)
                values.push_back(L"--start");
            values.push_back(OPTIONS[action - 1]);
            values.push_back(INPUT_PATH);
            auto parsed = gui_parse_arguments(values);
            if (parsed.path != INPUT_PATH || parsed.operation != OPERATIONS[action - 1] ||
                parsed.auto_start != start)
                throw std::runtime_error("Explorer operation / start mapping mismatch");
            auto arguments = gui_shell_arguments(action, INPUT_PATH);
            if (arguments.find(L"--start") != std::wstring::npos && !start)
                throw std::runtime_error("Cleanup or settings action must not auto-start");
#ifdef _WIN32
            auto command = std::wstring(L"astrozip_gui.exe") + arguments;
            int count = 0;
            auto argv = CommandLineToArgvW(command.c_str(), &count);
            if (!argv)
                throw std::runtime_error("Cannot parse Explorer launch command");
            std::vector<std::wstring> actual(argv + 1, argv + count);
            LocalFree(argv);
            auto shell_parsed = gui_parse_arguments(actual);
            if (shell_parsed.path != INPUT_PATH || shell_parsed.operation != parsed.operation ||
                shell_parsed.auto_start != start)
                throw std::runtime_error("Actual Explorer command round trip failed");
#endif
        }
        for (auto cleanup : {L"--clean=compressed", L"--clean=original"}) {
            bool rejected = false;
            try {
                (void)gui_parse_arguments({L"--start", cleanup, INPUT_PATH});
            } catch (const std::runtime_error &) {
                rejected = true;
            }
            if (!rejected)
                throw std::runtime_error("Automatic cleanup launch must be rejected");
        }
        if (gui_parse_arguments({L"image.AZ"}).operation != 1 ||
            gui_parse_arguments({}).operation != 0)
            throw std::runtime_error("Default GUI launch changed");
        GuiCleanupSummary summary;
        if (summary.can_close())
            throw std::runtime_error("Missing cleanup summary must keep the window");
        summary.observe("CLEANUP_RETAINED: 0");
        if (summary.can_close())
            throw std::runtime_error("Incomplete cleanup summary must keep the window");
        summary.observe("=== END CLEANUP RETAINED LIST ===");
        if (!summary.can_close())
            throw std::runtime_error("Complete zero-retained summary should permit close");
        summary.observe("CLEANUP_RETAINED: 1\r");
        summary.observe("=== END CLEANUP RETAINED LIST ===\r");
        if (summary.can_close())
            throw std::runtime_error("Retained files must keep the window");
        for (auto malformed : {"CLEANUP_RETAINED: -1", "CLEANUP_RETAINED: 0junk",
                               "CLEANUP_RETAINED: ", "CLEANUP_RETAINED: 18446744073709551616"}) {
            summary.observe(malformed);
            summary.observe("=== END CLEANUP RETAINED LIST ===");
            if (summary.can_close())
                throw std::runtime_error("Malformed cleanup count must keep the window");
        }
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
