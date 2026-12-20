#pragma once
#include "plan.hpp"


// Compress independent regions and publish a fully verified container stream.
void pack(const Path &src, Temp &t, const Plan &plan, State st, Pool &pool, unsigned window) {
    Reader r(src);

    check(r.length == st.size);

    bool allow_rans = std::any_of(plan.regions.begin(), plan.regions.end(), [](const Region &r) {
        return r.mode.integer && r.mode.w <= 2 && !r.mode.store;
    });
    auto header = make_header(src, st, plan.type, allow_rans);
    Hash raw, prefix;
    Samples samples(st.size);
    std::ofstream o(t.p, std::ios::binary);

    write_bytes(o, header);
    prefix.feed(header);

    B idx(24);

    magic(idx, 0, "AZINDEX1");
    put(idx, 16, 24);

    U pos = header.size(), count = 0;
    std::deque<std::future<Encoded>> jobs;
    auto drain = [&] {
        auto e = jobs.front().get();

        jobs.pop_front();

        U j = idx.size();

        check(j + 24 <= 256 * MEBIBYTE, "Index too large", 5);
        idx.resize(j + 24);
        put(idx, j, read_int(e.header, 36, 8), 8);
        put(idx, j + 8, pos, 8);
        put(idx, j + 16, read_int(e.header, 0, 8), 8);
        write_bytes(o, e.header);
        write_bytes(o, e.data);
        prefix.feed(e.header);
        prefix.feed(e.data);
        pos += 44 + e.data.size();
        ++count;
    };

    for (size_t k = 0; k < plan.regions.size(); k++) {
        auto [off, m] = plan.regions[k];
        U end = k + 1 < plan.regions.size() ? plan.regions[k + 1].start : st.size;

        while (off < end) {
            U n = std::min(BLOCK_SIZE, end - off);
            B v = r.get(off, n);

            raw.feed(v);
            samples.update(off, v);
            jobs.push_back(pool.run([d = std::move(v), m, off, metrics = g_metrics]() mutable {
                MetricsScope scope(metrics);
                auto begin = std::chrono::steady_clock::now();
                auto result = encode(std::move(d), m, off);

                if (metrics)
                    metrics->encode_ns += elapsed_ns(begin);

                return result;
            }));
            // Share block slots across active files. Backpressure limits out-of-order blocks.
            unsigned share = pool.block_window(window);

            while (jobs.size() >= share)
                drain();

            off += n;
        }
    }

    while (!jobs.empty())
        drain();

    put(idx, 8, count, 8);
    put(idx, 20, crc(idx));
    write_bytes(o, idx);
    prefix.feed(idx);

    U end = pos + idx.size();

    finish(o, t.p);

    B f(160);

    put(f, 0, read_int(header, 8));
    put(f, 8, st.size, 8);
    put(f, 16, end + 160, 8);
    put(f, 24, count, 8);
    put(f, 32, pos, 8);
    put(f, 40, idx.size(), 8);
    copy_to(f, 48, raw.digest());
    copy_to(f, 80, samples.digest());
    {
        Reader tmp(t.p);

        copy_to(f, 96, sample(tmp, end));
    }
    put(f, 144, 160);
    magic(f, 152, "AZIPEND!");
    f = seal(f, prefix, 0);
    {
        std::ofstream tail(t.p, std::ios::binary | std::ios::app);

        write_bytes(tail, f);
        finish(tail, t.p);
    }

    auto verify_started = std::chrono::steady_clock::now();
    if (g_metrics)
        g_metrics->verifying = true;
    auto checked = verify(t.p, 2, {}, nullptr, &pool, window);
    if (g_metrics) {
        g_metrics->full_verify_ns += elapsed_ns(verify_started);
        g_metrics->verifying = false;
    }

    check(checked.meta.footer == f);
    f = seal(f, checked.prefix, 1);
    {
        std::ofstream tail(t.p, std::ios::binary | std::ios::in | std::ios::out);

        tail.seekp(end);
        write_bytes(tail, f);
        finish(tail, t.p);
    }

    Reader tmp(t.p);

    check(inspect(tmp).footer == f, "Final footer mismatch");
}
