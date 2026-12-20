#pragma once
#include "file_io.hpp"

// Buffered native writes to an existing empty temporary file; publication stays outside this class.
struct NativeOutput : std::streambuf {
#ifdef _WIN32
    HANDLE handle = INVALID_HANDLE_VALUE;
#else
    int handle = -1;
#endif


    // Open only the temporary file that the caller has already created exclusively.
    explicit NativeOutput(const Path &path) {
        check(fs::file_size(path) == 0, "Native output requires an empty temporary file", 7);
#ifdef _WIN32
        handle = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                             FILE_ATTRIBUTE_NORMAL, nullptr);
        check(handle != INVALID_HANDLE_VALUE, "Cannot open native output", 7);
#else
        handle = ::open(path.c_str(), O_WRONLY | O_NOFOLLOW);
        check(handle >= 0, "Cannot open native output", 7);
#endif
    }


    // Keep native handle ownership unique.
    NativeOutput(const NativeOutput &) = delete;


    // Keep native handle ownership unique.
    NativeOutput &operator=(const NativeOutput &) = delete;


    // Complete all partial writes; callers enable badbit exceptions to preserve failure codes.
    std::streamsize xsputn(const char *data, std::streamsize count) override {
        check(count >= 0, "Negative native write length", 7);
        size_t done = 0;
        size_t total = static_cast<size_t>(count);
        while (done < total) {
            cancel();
            // Bound each syscall before narrowing to the Windows DWORD length.
            size_t requested = std::min<size_t>(total - done, 1u << 30);
#ifdef _WIN32
            DWORD written = 0;
            if (!WriteFile(handle, data + done, static_cast<DWORD>(requested), &written, nullptr)) {
                DWORD error = GetLastError();
                throw Failure("Native write failed",
                              error == ERROR_DISK_FULL || error == ERROR_HANDLE_DISK_FULL ? 4 : 7);
            }
#else
            ssize_t written = ::write(handle, data + done, requested);
            if (written < 0 && errno == EINTR)
                continue;
            check(written >= 0, "Native write failed", errno == ENOSPC || errno == EDQUOT ? 4 : 7);
#endif
            check(written > 0, "Native output made no progress", 7);
            done += static_cast<size_t>(written);
        }
        return count;
    }


    // Drain the stream adapter; durability is explicitly enforced by finish().
    int sync() override {
        return 0;
    }


    // Synchronize persisted bytes and close before readback and metadata restoration.
    void finish() {
#ifdef _WIN32
        if (!FlushFileBuffers(handle)) {
            DWORD error = GetLastError();
            throw Failure("Native output sync failed",
                          error == ERROR_DISK_FULL || error == ERROR_HANDLE_DISK_FULL ? 4 : 7);
        }
        bool closed = CloseHandle(handle) != 0;
        handle = INVALID_HANDLE_VALUE;
#else
        int result;
        do {
            result = ::fsync(handle);
        } while (result < 0 && errno == EINTR);
        check(result == 0, "Native output sync failed", errno == ENOSPC || errno == EDQUOT ? 4 : 7);
        bool closed = ::close(handle) == 0;
        handle = -1;
#endif
        check(closed, "Native output close failed", 7);
    }


    // Close on exceptions; Temp removes unfinished output without deleting the source.
    ~NativeOutput() {
#ifdef _WIN32
        if (handle != INVALID_HANDLE_VALUE)
            CloseHandle(handle);
#else
        if (handle >= 0)
            ::close(handle);
#endif
    }
};
