#pragma once
#include "pending.hpp"

struct ActiveFiles {
    Pool &pool;


    // Increment the active-file count for memory-window sharing.
    explicit ActiveFiles(Pool &value) : pool(value) {
        ++pool.active_files;
    }


    // Release owned resources when this scope ends.
    ~ActiveFiles() {
        --pool.active_files;
    }
};
