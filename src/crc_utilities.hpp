#pragma once
#include "failure.hpp"

#if defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__) || defined(__i386__)
#include <nmmintrin.h>
#ifdef _MSC_VER
#include <intrin.h>
#endif
#endif

// Diagnostic override only: preserve the byte-for-byte portable reference for A/B checks.
inline std::atomic<bool> g_force_portable_crc{false};


// Compute the format's CRC32C through the portable byte-table reference implementation.
uint32_t crc_portable(View bytes) {
    // Reflected Castagnoli table retained unchanged from earlier AZ releases.
    static const auto CRC_TABLE = [] {
        std::array<uint32_t, 256> table{};
        for (unsigned index = 0; index < 256; ++index) {
            uint32_t value = index;
            for (unsigned bit = 0; bit < 8; ++bit)
                value = (value >> 1) ^ ((value & 1) ? 0x82f63b78u : 0);
            table[index] = value;
        }
        return table;
    }();
    uint32_t value = ~0u;
    for (uint8_t byte : bytes)
        value = (value >> 8) ^ CRC_TABLE[(value ^ byte) & 255];
    return ~value;
}


// Detect the CRC32C instruction at runtime without requiring it on other CPUs.
bool crc_hardware_available() {
    // CPU support is immutable for the lifetime of this process.
    static const bool CPU_HAS_CRC32C = [] {
#if defined(_M_X64) || defined(_M_IX86)
        int registers[4]{};
        __cpuid(registers, 1);
        return (registers[2] & (1 << 20)) != 0;
#elif defined(__x86_64__) || defined(__i386__)
        return __builtin_cpu_supports("sse4.2") != 0;
#else
        return false;
#endif
    }();
    return CPU_HAS_CRC32C;
}

#if defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__) || defined(__i386__)


// Use established x86 CRC32C instructions; memcpy permits unaligned metadata and payload spans.
#if defined(__GNUC__) || defined(__clang__)
__attribute__((target("sse4.2")))
#endif
uint32_t crc_x86(View bytes) {
    size_t offset = 0;
    uint32_t value = ~0u;
#if defined(_M_X64) || defined(__x86_64__)
    uint64_t wide = value;
    while (bytes.size() - offset >= sizeof(uint64_t)) {
        uint64_t word;
        std::memcpy(&word, bytes.data() + offset, sizeof(word));
        wide = _mm_crc32_u64(wide, word);
        offset += sizeof(word);
    }
    value = static_cast<uint32_t>(wide);
#endif
    while (bytes.size() - offset >= sizeof(uint32_t)) {
        uint32_t word;
        std::memcpy(&word, bytes.data() + offset, sizeof(word));
        value = _mm_crc32_u32(value, word);
        offset += sizeof(word);
    }
    while (offset < bytes.size())
        value = _mm_crc32_u8(value, bytes[offset++]);
    return ~value;
}
#endif


// Dispatch to a supported instruction set, retaining the portable checksum on other platforms.
uint32_t crc(View bytes) {
#if defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__) || defined(__i386__)
    if (!g_force_portable_crc.load(std::memory_order_relaxed) && crc_hardware_available())
        return crc_x86(bytes);
#endif
    return crc_portable(bytes);
}


// Name the checksum backend actually selected by this process.
const char *crc_backend_name() {
    return !g_force_portable_crc.load(std::memory_order_relaxed) && crc_hardware_available()
               ? "hardware-crc32c"
               : "portable-crc32c";
}
