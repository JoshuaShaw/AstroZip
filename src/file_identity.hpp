#pragma once
#include "state.hpp"

#ifdef _WIN32


// Convert a Windows FILETIME pair into a 64-bit tick count.
U ft(FILETIME f) {
    return (U(f.dwHighDateTime) << 32) | f.dwLowDateTime;
}


// Convert Unix nanoseconds into Windows FILETIME ticks.
FILETIME win_time(int64_t ns) {
    U t = ns / 100 + 116444736000000000LL;

    return {DWORD(t), DWORD(t >> 32)};
}


// Read file identity and retained metadata while rejecting symbolic links.
State state(const Path &p) {
    HANDLE h = CreateFileW(p.c_str(), FILE_READ_ATTRIBUTES, 7, nullptr, OPEN_EXISTING,
                           FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    BY_HANDLE_FILE_INFORMATION s{};
    FILE_ID_INFO id{};
    bool ok = h != INVALID_HANDLE_VALUE && GetFileInformationByHandle(h, &s) &&
              GetFileInformationByHandleEx(h, FileIdInfo, &id, sizeof(id));

    if (h != INVALID_HANDLE_VALUE)
        CloseHandle(h);

    check(ok && !(s.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT), "Unknown identity or link",
          5);

    State a{(U(s.nFileSizeHigh) << 32) | s.nFileSizeLow, id.VolumeSerialNumber, 0};

    memcpy(&a.id, id.FileId.Identifier, 8);
    memcpy(&a.high, id.FileId.Identifier + 8, 8);
    a.modified = int64_t((ft(s.ftLastWriteTime) - 116444736000000000ULL) * 100);
    a.birth = int64_t((ft(s.ftCreationTime) - 116444736000000000ULL) * 100);
    a.attr = s.dwFileAttributes & 3;
    a.valid = 11;
    a.os = 1;

    return a;
}
#else


// Read file identity and retained metadata while rejecting symbolic links.
State state(const Path &p) {
    struct stat s{};

    check(!lstat(p.c_str(), &s) && !S_ISLNK(s.st_mode), "Unknown identity or link", 5);

    State a{U(s.st_size), U(s.st_dev), U(s.st_ino)};

#ifdef __APPLE__
    auto t = s.st_mtimespec;
    a.os = 3;
    a.birth = int64_t(U(s.st_birthtimespec.tv_sec) * 1000000000 + s.st_birthtimespec.tv_nsec);
    a.valid |= 1;
#else
    auto t = s.st_mtim;
    a.os = 2;
#endif
    a.modified = int64_t(U(t.tv_sec) * 1000000000 + t.tv_nsec);
    a.mode = s.st_mode & 0777;
    a.valid |= 4;

    return a;
}
#endif


// Compare filesystem identity without comparing mutable file attributes.
bool same_id(State a, State b) {
    return a.volume == b.volume && a.id == b.id && a.high == b.high;
}


// Reject a file whose identity or recorded metadata changed since scanning.
void unchanged(const Path &p, State before) {
    check(state(p) == before, "File changed since scan", 5);
}
// Hold both names during the final check. POSIX advisory locks only protect
// against cooperating writers. Never clear a read-only attribute to delete.
#ifndef _WIN32
#include <sys/file.h>
#endif
