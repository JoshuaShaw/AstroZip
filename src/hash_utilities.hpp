#pragma once
#include "hash.hpp"


// Compute the complete BLAKE3 digest of an in-memory byte span.
B hash_of(View v) {
    Hash h;

    h.feed(v);

    return h.digest();
}


// Compare a calculated digest with the corresponding stored field.
void match(View b, size_t pos, const B &d) {
    check(pos + d.size() <= b.size() && std::equal(d.begin(), d.end(), b.begin() + pos),
          "BLAKE3 mismatch");
}
// Per-file counters are atomic because codec workers update them concurrently.
