#pragma once
#include "native_input.hpp"

struct Reader {
    std::ifstream in;
    std::unique_ptr<NativeInput> native;
    U length, at = 0;


    // Open the selected read-only backend and record its bounded file length.
    Reader(const Path &p, unsigned backend = 0) : length(fs::file_size(p)) {
        check(backend <= 2 && length <= INT64_MAX, "Cannot read input", 5);
        if (backend == 0) {
            in.open(p, std::ios::binary);
            check(bool(in), "Cannot read input", 5);
        } else {
            native = std::make_unique<NativeInput>(p, backend == 2);
        }
    }


    // Read an exact bounded file range and account for read service time.
    B get(U off, U n, unsigned kind = 0) {
        cancel();
        check(off <= length && n <= length - off, "Truncated file");

        auto read_started = std::chrono::steady_clock::now();
        if (g_metrics && !g_metrics->readback)
            g_metrics->phase = 1;

        // Categories: metadata, samples, index, archive blocks, complete hash pass.
        ReadMetrics *detail = nullptr;
        if (g_metrics && g_metrics->diagnostics)
            detail = &(g_metrics->readback ? g_metrics->readback_reads : g_metrics->source_reads)
                          .at(kind);

        U seek_time = 0;
        if (at != off) {
            auto started = std::chrono::steady_clock::now();
            if (native)
                native->seek_to(off);
            else
                in.seekg(static_cast<std::streamoff>(off));
            if (detail) {
                seek_time = elapsed_ns(started);
                ++detail->seek_calls;
            }
        }

        auto allocation_started = std::chrono::steady_clock::now();
        B b(n);
        U allocation_time = detail ? elapsed_ns(allocation_started) : 0;
        auto io_started = std::chrono::steady_clock::now();

        if (n) {
            if (native)
                native->read_into(off, b);
            else
                in.read(reinterpret_cast<char *>(b.data()), static_cast<std::streamsize>(n));
        }

        if (detail) {
            U io_time = elapsed_ns(io_started);
            ++detail->calls;
            detail->bytes += n;
            detail->allocation_ns += allocation_time;
            detail->seek_ns += seek_time;
            detail->io_ns += io_time;
            if (detail->calls == 1 || io_time > detail->slowest_ns) {
                detail->slowest_ns = io_time;
                detail->slowest_offset = off;
                detail->slowest_bytes = n;
            }
        }

        check(native || bool(in), "Read failed", 5);

        if (g_metrics) {
            if (!g_metrics->readback)
                g_metrics->read_ns += elapsed_ns(read_started);

            g_metrics->read_bytes += n;
        }

        at = off + n;

        return b;
    }
};
