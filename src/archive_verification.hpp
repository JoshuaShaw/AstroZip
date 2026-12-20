#pragma once
#include "verified.hpp"
#include "native_output.hpp"


// Validate archive blocks and optionally restore them in bounded parallel order.
Verified verify(const Path &p, int level, const Path &partner = {}, std::ostream *out = nullptr,
                Pool *decode_pool = nullptr, unsigned decode_window = 1,
                unsigned reader_backend = 0) {
    Reader r(p, reader_backend);
    Meta a = inspect(r);
    auto &f = a.footer;

    if (!f[4] || out)
        level = 2;

    match(f, 96, sample(r, a.end));

    std::optional<Reader> original;

    if (!partner.empty()) {
        original.emplace(partner, reader_backend);
        check(original->length == a.size, "Paired file length differs");
        match(f, 80, sample(*original, a.size));
    }

    Hash prefix, raw;
    Samples raw_samples(a.size);

    if (level) {
        U bytes = a.end - a.idx;

        check(bytes <= 256 * MEBIBYTE, "Index exceeds current reader limit");

        auto ix = r.get(a.idx, bytes, 2);

        crc_check(ix, 20);
        prefix.feed(a.header);

        U pos = a.header.size(), off = 0;
        std::deque<std::future<B>> decoded_blocks;
        std::deque<U> decoded_offsets;
        auto consume = [&] {
            auto wait_started = std::chrono::steady_clock::now();
            B plain = decoded_blocks.front().get();
            if (g_metrics && g_metrics->diagnostics) {
                g_metrics->consumer_wait_ns += elapsed_ns(wait_started);
                ++g_metrics->consumer_calls;
            }

            decoded_blocks.pop_front();

            U plain_offset = decoded_offsets.front();

            decoded_offsets.pop_front();

            if (original)
                check(plain == original->get(plain_offset, plain.size()), "Paired data differs");

            if (out)
                write_bytes(*out, plain);

            auto check_started = std::chrono::steady_clock::now();
            raw.feed(plain);
            raw_samples.update(plain_offset, plain);
            if (g_metrics)
                g_metrics->check_ns += elapsed_ns(check_started);

            if (g_metrics)
                ++g_metrics->blocks;
        };

        for (U k = 0; k < a.count; k++) {
            U j = 24 + 24 * k;

            check(pos <= a.idx - 44 && read_int(ix, j, 8) == off && read_int(ix, j + 8, 8) == pos,
                  "Index discontinuity");

            auto head = r.get(pos, 44, 3);

            prefix.feed(head);

            U n = read_int(head, 0, 8), s = read_int(head, 8, 8), id = read_int(head, 16, 2),
              w = head[19];

            check(n && n <= read_int(a.header, 48) && s && s <= n && s <= a.idx - pos - 44 &&
                      str(head, 32, 4) == "AZBK" && read_int(head, 36, 8) == off &&
                      read_int(ix, j + 16, 8) == n && off <= a.size && n <= a.size - off,
                  "Invalid block boundaries");
            check(head[18] == 1 && id <= 5 &&
                      ((id <= 1 && w == 1) || (id == 2 && (w == 2 || w == 4 || w == 8)) ||
                       (id == 4 && (read_int(a.header, 32, 8) & 1) && (w == 1 || w == 2)) ||
                       (id == 5 && (read_int(a.header, 32, 8) & 2) && (w == 1 || w == 2)) ||
                       (id == 3 && (w == 1 || w == 2 || w == 4))) &&
                      n % w == 0 &&
                      read_int(head, 20) <= U((id == 3 || id == 4 || id == 5) && w > 1) &&
                      (id || s == n),
                  "Unsupported block");

            auto stored = r.get(pos + 44, s, 3);

            auto check_started = std::chrono::steady_clock::now();
            prefix.feed(stored);
            check(read_int(head, 24) == crc(stored), "Stored CRC mismatch");
            if (g_metrics)
                g_metrics->check_ns += elapsed_ns(check_started);

            if (level == 2) {
                Metrics *metrics = g_metrics;
                auto queued_at = std::chrono::steady_clock::now();
                auto job = [head = std::move(head), stored = std::move(stored), metrics,
                            queued_at]() mutable {
                    MetricsScope scope(metrics);
                    auto started = std::chrono::steady_clock::now();
                    if (metrics && metrics->diagnostics)
                        metrics->queue_ns += elapsed_ns(queued_at);

                    if (metrics)
                        metrics->phase = 2;

                    auto result = decode(head, std::move(stored));

                    if (metrics)
                        metrics->decode_ns += elapsed_ns(started);

                    return result;
                };

                decoded_offsets.push_back(off);

                if (decode_pool)
                    decoded_blocks.push_back(decode_pool->run(std::move(job)));
                else {
                    std::promise<B> result;

                    try {
                        result.set_value(job());
                    } catch (...) {
                        result.set_exception(std::current_exception());
                    }

                    decoded_blocks.push_back(result.get_future());
                }

                unsigned limit =
                    decode_pool ? decode_pool->block_window(decode_window, read_int(a.header, 48))
                                : std::max(1u, decode_window);
                while (!decoded_blocks.empty() && decoded_blocks.size() >= limit)
                    consume();
            }

            pos += 44 + s;
            off += n;
        }

        while (!decoded_blocks.empty())
            consume();

        check(pos == a.idx && off == a.size);
        prefix.feed(ix);
        check(seal(f, prefix, f[4]) == f, "Archive digest mismatch");

        if (level == 2) {
            match(f, 48, raw.digest());
            match(f, 80, raw_samples.digest());
        } else if (original)
            match(f, 48, stream_hash(*original, a.size).digest());
    }

    return {std::move(a), prefix, level};
}


// Restore an archive, synchronize output and verify the persisted bytes.
void unpack(const Path &src, Temp &t, Pool &pool, unsigned window, unsigned reader_backend = 0,
            unsigned writer_backend = 0) {
    check(writer_backend <= 1, "Unknown output backend", 1);
    std::ofstream stream;
    std::unique_ptr<NativeOutput> native;
    std::unique_ptr<std::ostream> native_stream;
    if (writer_backend == 0) {
        stream.open(t.p, std::ios::binary);
        check(bool(stream), "Cannot open output stream", 7);
    } else {
        native = std::make_unique<NativeOutput>(t.p);
        native_stream = std::make_unique<std::ostream>(native.get());
        native_stream->exceptions(std::ios::badbit | std::ios::failbit);
    }
    std::ostream &output = native ? *native_stream : stream;
    auto result = verify(src, 2, {}, &output, &pool, window, reader_backend);

    if (native) {
        output.flush();
        auto started = std::chrono::steady_clock::now();
        if (g_metrics)
            g_metrics->phase = 4;
        native->finish();
        if (g_metrics)
            g_metrics->sync_ns += elapsed_ns(started);
    } else {
        finish(stream, t.p);
    }
    {
        auto started = std::chrono::steady_clock::now();

        if (g_metrics) {
            g_metrics->readback = true;
            g_metrics->phase = 5;
        }

        Reader readback(t.p, reader_backend);

        check(readback.length == result.meta.size);
        match(result.meta.footer, 48, stream_hash(readback, readback.length).digest());
        match(result.meta.footer, 80, sample(readback, readback.length));

        if (g_metrics) {
            g_metrics->readback_ns += elapsed_ns(started);
            g_metrics->readback = false;
        }
    }
    restore(t.p, result.meta.attributes);
}
