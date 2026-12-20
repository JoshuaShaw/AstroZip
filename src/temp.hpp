#pragma once
#include "file_attributes.hpp"

struct Temp {
    Path p;
    State initial{};
    bool active = true;


    // Create a uniquely named temporary output and record its identity.
    explicit Temp(Path target) {
        p = target.parent_path() / (".astrozip-" + std::to_string(std::random_device{}()) + "-" +
                                    std::to_string(std::random_device{}()) + ".tmp");
        check(exclusive(p), "Cannot create temporary file", 5);
        initial = state(p);
    }


    // Publish verified temporary output without overwriting another file.
    void commit(const Path &dst) {
        cancel();
        check(same_id(state(p), initial), "Temporary file replaced", 5);
#ifdef _WIN32
        check(MoveFileExW(p.c_str(), dst.c_str(), MOVEFILE_WRITE_THROUGH),
              "Cannot publish without overwrite", 5);
#else
        check(!link(p.c_str(), dst.c_str()), "Cannot publish without overwrite", 5);
        check(!unlink(p.c_str()), "Cannot unlink temporary name", 5);
        int fd = open(dst.parent_path().c_str(), O_RDONLY | O_DIRECTORY);
        if (fd >= 0) {
            int rc = fsync(fd);

            close(fd);
            check(!rc, "Directory sync failed", 5);
        } else
            throw Failure("Directory sync unavailable", 5);
#endif
        active = false;
        check(same_id(state(dst), initial), "Published target changed", 5);
    }


    // Release owned resources when this scope ends.
    ~Temp() {
        if (active)
            try {
                if (same_id(state(p), initial))
                    fs::remove(p);
            } catch (...) {
            }
    }
};
