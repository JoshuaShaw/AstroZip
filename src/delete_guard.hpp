#pragma once
#include "file_identity.hpp"

struct DeleteGuard {
#ifdef _WIN32
    HANDLE h;


    // Acquire an identity-preserving handle or advisory deletion lock.
    DeleteGuard(const Path &p, bool deleting) {
        h = CreateFileW(p.c_str(), FILE_READ_ATTRIBUTES | (deleting ? DELETE : 0), FILE_SHARE_READ,
                        nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        check(h != INVALID_HANDLE_VALUE, "File busy or no delete permission", 5);
    }


    // Remove only the guarded and revalidated source entry.
    void remove(const Path &) {
        FILE_DISPOSITION_INFO data{TRUE};

        check(SetFileInformationByHandle(h, FileDispositionInfo, &data, sizeof(data)),
              "Delete failed", 5);
    }


    // Release owned resources when this scope ends.
    ~DeleteGuard() {
        CloseHandle(h);
    }
#else
    int fd;


    // Acquire an identity-preserving handle or advisory deletion lock.
    DeleteGuard(const Path &p, bool) {
        fd = open(p.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
        check(fd >= 0, "Cannot guard deletion", 5);

        if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
            close(fd);
            throw Failure("File busy or locks unavailable", 5);
        }
    }


    // Remove only the guarded and revalidated source entry.
    void remove(const Path &p) {
        check(fs::remove(p), "Delete failed", 5);
    }


    // Release owned resources when this scope ends.
    ~DeleteGuard() {
        close(fd);
    }
#endif
};
