#pragma once
#include "size_format.hpp"

// A read-only native handle shared by the probe and optional decompression backend.
struct NativeInput {
#ifdef _WIN32
    HANDLE handle = INVALID_HANDLE_VALUE;
#else
    int handle = -1;
#endif
    U at = 0;


    // Open without requesting write access; sequential is only a cache hint.
    NativeInput(const Path &path, bool sequential) {
#ifdef _WIN32
        handle =
            CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                        sequential ? FILE_FLAG_SEQUENTIAL_SCAN : FILE_ATTRIBUTE_NORMAL, nullptr);
        check(handle != INVALID_HANDLE_VALUE, "Native open failed", 5);
#else
        handle = ::open(path.c_str(), O_RDONLY);
        check(handle >= 0, "Native open failed", 5);
#if defined(__linux__)
        if (sequential)
            (void)posix_fadvise(handle, 0, 0, POSIX_FADV_SEQUENTIAL);
#else
        (void)sequential;
#endif
#endif
    }


    // Prevent duplicate ownership of a native handle.
    NativeInput(const NativeInput &) = delete;


    // Prevent duplicate ownership of a native handle.
    NativeInput &operator=(const NativeInput &) = delete;


    // Position the native input; POSIX pread carries the offset in each request.
    void seek_to(U offset) {
        check(offset <= INT64_MAX, "Native offset exceeds signed range", 5);
#ifdef _WIN32
        if (at != offset) {
            LARGE_INTEGER position{};
            position.QuadPart = static_cast<LONGLONG>(offset);
            check(SetFilePointerEx(handle, position, nullptr, FILE_BEGIN) != 0,
                  "Native seek failed", 5);
        }
#endif
        at = offset;
    }


    // Read an exact span, retaining native buffering and the operating-system cache.
    void read_into(U offset, std::span<uint8_t> buffer) {
        seek_to(offset);
        size_t done = 0;
        while (done < buffer.size()) {
            cancel();
#ifdef _WIN32
            // Cap each request at 1 GiB before the size_t-to-DWORD conversion.
            DWORD received = 0;
            DWORD requested = static_cast<DWORD>(std::min<size_t>(buffer.size() - done, 1u << 30));
            check(ReadFile(handle, buffer.data() + done, requested, &received, nullptr) != 0 &&
                      received,
                  "Native read failed", 5);
#else
            ssize_t received = ::pread(handle, buffer.data() + done, buffer.size() - done,
                                       static_cast<off_t>(offset + done));
            if (received < 0 && errno == EINTR)
                continue;
            check(received > 0, "Native read failed", 5);
#endif
            done += static_cast<size_t>(received);
        }
        at = offset + buffer.size();
    }


    // Close the handle without changing the input file.
    ~NativeInput() {
#ifdef _WIN32
        if (handle != INVALID_HANDLE_VALUE)
            CloseHandle(handle);
#else
        if (handle >= 0)
            ::close(handle);
#endif
    }
};
