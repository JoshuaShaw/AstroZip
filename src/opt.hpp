#pragma once
#include "operation.hpp"

struct Opt {
    Path root, log;
    Op op = NONE;
    int del = 0, level = -1;
    unsigned threads = 0, file_jobs = 0, progress_seconds = 5;
    unsigned reader_backend = 0, writer_backend = 0;
    bool profile = false, file_jobs_auto = true, portable_crc = false;
    U memory = 0;
    bool dry = false;


    // Return whether this operation only removes verified duplicate data.
    bool clean() const {
        return op >= CLEANRAW;
    }


    // Return whether the selected operation can delete an input file.
    bool deletes() const {
        return del || clean();
    }


    // Return whether the source is an archive rather than a raw file.
    bool reverse() const {
        return op == UNPACK || op == CLEANAZ;
    }
};
