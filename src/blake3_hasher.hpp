#pragma once
// LLVM-only test adapter storage, not used in production builds.
struct alignas(64) blake3_hasher {
    unsigned char state[4096]{};
};
