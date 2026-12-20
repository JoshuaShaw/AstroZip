#pragma once
#include "reader.hpp"

struct Samples {
    std::vector<std::pair<U, U>> ranges;
    Hash hash;
    size_t next = 0;


    // Derive deterministic sample ranges from the original length.
    explicit Samples(U d) {
        if (d <= 262144)
            ranges.emplace_back(0, d);
        else {
            ranges.emplace_back(0, 4096);

            auto edge = [&](U i) {
                U w = d - 8192;

                return 4096 + (w / 62) * i + (w % 62) * i / 62;
            };

            for (int i = 0; i < 62; i++) {
                B seed(21);

                magic(seed, 0, "AZSAMPLE1");
                put(seed, 9, d, 8);
                put(seed, 17, i);

                U off = edge(i) + read_int(hash_of(seed), 0, 8) % (edge(i + 1) - edge(i) - 4095);

                ranges.emplace_back(off, 4096);
            }

            ranges.emplace_back(d - 4096, 4096);
        }
    }


    // Add bytes intersecting the remaining deterministic sample ranges.
    void update(U start, View data) {
        U limit = start + data.size();

        while (next < ranges.size()) {
            auto [off, n] = ranges[next];

            if (off >= limit)
                break;

            U left = std::max(start, off), right = std::min(off + n, limit);

            check(right >= left);
            hash.feed(data.subspan(left - start, right - left));

            if (off + n > limit)
                break;

            ++next;
        }
    }


    // Finalize a copy of the running digest without changing its state.
    B digest() {
        check(next == ranges.size());

        return hash.digest(16);
    }
};
