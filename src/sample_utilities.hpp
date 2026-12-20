#pragma once
#include "samples.hpp"


// Hash the deterministic sample ranges without decoding an archive.
B sample(Reader &r, U d) {
    Samples s(d);

    for (auto [off, n] : s.ranges)
        s.hash.feed(r.get(off, n, 1));

    return s.hash.digest(16);
}


// Hash a complete file prefix using bounded read buffers.
Hash stream_hash(Reader &r, U n) {
    Hash h;

    for (U i = 0; i < n; i += BLOCK_SIZE)
        h.feed(r.get(i, std::min(BLOCK_SIZE, n - i), 4));

    return h;
}
