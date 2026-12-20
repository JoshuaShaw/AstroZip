#pragma once
#include "delete_guard.hpp"


// Restore supported timestamps, permissions and read-only attributes.
void restore(const Path &p, View v) {
    if (v.empty())
        return;

    unsigned flags = unsigned(read_int(v, 24)), mode = unsigned(read_int(v, 16)),
             attr = unsigned(read_int(v, 20));
    int64_t t = read_int(v, 8, 8);

#ifdef _WIN32
    HANDLE h = CreateFileW(p.c_str(), FILE_WRITE_ATTRIBUTES, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    FILETIME birth = win_time(read_int(v, 0, 8)), mt = win_time(t);
    bool ok = SetFileTime(h, (flags & 1) ? &birth : nullptr, nullptr, (flags & 2) ? &mt : nullptr);
    CloseHandle(h);
    if ((flags & 4) && !(mode & 0222))
        attr |= 1;
    check(ok && SetFileAttributesW(p.c_str(), (attr & 3) ? (attr & 3) : FILE_ATTRIBUTE_NORMAL),
          "Cannot restore attributes", 5);
#else
    if (flags & 2) {
        timespec ts[2] = {{0, UTIME_OMIT}, {time_t(t / 1000000000), long(t % 1000000000)}};

        if (ts[1].tv_nsec < 0) {
            ts[1].tv_sec--;
            ts[1].tv_nsec += 1000000000;
        }

        check(!utimensat(AT_FDCWD, p.c_str(), ts, AT_SYMLINK_NOFOLLOW), "Cannot restore mtime", 5);
    }
    mode = (flags & 4) ? (mode & 0777) : 0600;
    if ((flags & 8) && (attr & 1))
        mode &= ~0222u;
    check(!chmod(p.c_str(), mode), "Cannot restore permissions", 5);
#endif
}


// Create a new temporary name without replacing an existing filesystem entry.
bool exclusive(const Path &p) {
#ifdef _WIN32
    HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    CloseHandle(h);
#else
    int fd = open(p.c_str(), O_CREAT | O_EXCL | O_WRONLY, 0600);
    if (fd < 0)
        return false;
    close(fd);
#endif

    return true;
}


// Request durable synchronization of a completed output file.
void sync_file(const Path &p) {
#ifdef _WIN32
    HANDLE h =
        CreateFileW(p.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    bool ok = FlushFileBuffers(h);
    CloseHandle(h);
#else
    int fd = open(p.c_str(), O_RDWR | O_NOFOLLOW);
    bool ok = fd >= 0 && !fsync(fd);
#ifdef POSIX_FADV_DONTNEED
    if (ok)
        posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED);
#endif
    if (fd >= 0)
        close(fd);
#endif
    check(ok, "Failed to sync output", 7);
}
