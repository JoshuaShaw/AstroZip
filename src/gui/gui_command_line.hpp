#pragma once
#include <string>
#include <string_view>
#include <stdexcept>
#include <vector>


// Quote exactly one argument using the Windows C/C++ command-line escaping rules.
inline std::wstring quote_windows_argument(std::wstring_view argument) {
    std::wstring result = L"\"";
    size_t slashes = 0;
    for (wchar_t value : argument) {
        if (value == L'\\') {
            ++slashes;
            continue;
        }
        result.append(slashes * (value == L'\"' ? 2 : 1), L'\\');
        slashes = 0;
        if (value == L'\"')
            result += L'\\';
        result += value;
    }
    result.append(slashes * 2, L'\\');
    result += L'\"';
    return result;
}


// Leave an incomplete trailing UTF-8 sequence buffered between pipe reads.
inline size_t gui_utf8_prefix(std::string_view bytes) {
    if (bytes.empty())
        return 0;
    size_t lead = bytes.size() - 1;
    while (lead > 0 && (static_cast<unsigned char>(bytes[lead]) & 0xc0u) == 0x80u)
        --lead;
    unsigned char value = static_cast<unsigned char>(bytes[lead]);
    size_t length = value < 0x80u ? 1 : value < 0xe0u ? 2 : value < 0xf0u ? 3 : 4;
    return bytes.size() - lead < length ? lead : bytes.size();
}


// Share the fixed Explorer child count between command construction and enumeration.
inline constexpr unsigned GUI_SHELL_ACTION_COUNT = 6;


// Hold the requested operation without starting work as a side effect of parsing.
struct GuiLaunchOptions {
    std::wstring path;
    unsigned operation = 0;
    bool auto_start = false;
};


// Parse explicit cleanup switches and reject automatic deletion launches.
inline GuiLaunchOptions gui_parse_arguments(std::vector<std::wstring> values) {
    GuiLaunchOptions options;
    if (!values.empty() && values.front() == L"--start") {
        options.auto_start = true;
        values.erase(values.begin());
    }
    if (values.empty() && !options.auto_start)
        return options;
    if (values.size() == 1 && !options.auto_start && !values[0].starts_with(L"--")) {
        options.path = values[0];
        auto base = options.path.find_last_of(L"/\\");
        auto dot = options.path.find_last_of(L'.');
        if (dot != std::wstring::npos && dot > (base == std::wstring::npos ? 0 : base + 1)) {
            auto extension = options.path.substr(dot);
            options.operation = extension.size() == 3 && extension[0] == L'.' &&
                (extension[1] == L'a' || extension[1] == L'A') &&
                (extension[2] == L'z' || extension[2] == L'Z') ? 1 : 0;
        }
        return options;
    }
    if (values.size() == 2) {
        if (values[0] == L"--compress")
            options.operation = 0;
        else if (values[0] == L"--decompress")
            options.operation = 1;
        else if (values[0] == L"--clean=compressed")
            options.operation = 2;
        else if (values[0] == L"--clean=original")
            options.operation = 3;
        else
            throw std::runtime_error("Unknown GUI operation");
        options.path = values[1];
        if (!options.path.empty() && (!options.auto_start || options.operation < 2))
            return options;
    }
    throw std::runtime_error(
        "Usage: astrozip_gui.exe [--compress|--decompress|--clean=compressed|--clean=original PATH]. "
        "--start is allowed only with --compress or --decompress.");
}


// Construct Explorer arguments; only the two existing conversion actions may auto-start.
inline std::wstring gui_shell_arguments(unsigned action, std::wstring_view path) {
    static constexpr const wchar_t *OPTIONS[] = {
        L" --compress ", L" --decompress ",
        L" --start --compress ", L" --start --decompress ",
        L" --clean=compressed ", L" --clean=original "};
    if (!action || action > GUI_SHELL_ACTION_COUNT)
        throw std::runtime_error("Invalid Explorer action");
    return std::wstring(OPTIONS[action - 1]) + quote_windows_argument(path);
}
