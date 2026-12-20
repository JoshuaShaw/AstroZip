#pragma once
#include "binary_utilities.hpp"

struct Hash {
    blake3_hasher h{};


    // Initialize the BLAKE3 hash state.
    Hash() {
        blake3_hasher_init(&h);
    }


    // Add an ordered byte span to the running BLAKE3 digest.
    void feed(View v) {
        blake3_hasher_update(&h, v.data(), v.size());
    }


    // Finalize a copy of the running digest without changing its state.
    B digest(int n = 32) const {
        B a(n);

        blake3_hasher_finalize(&h, a.data(), n);

        return a;
    }
};
