#pragma once
#include <string>
#include <string_view>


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
