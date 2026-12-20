#pragma once
#include "base.hpp"
#include "rans_entry.hpp"

// AZ codec 4/v1. One static model per block, exact unsigned pixel words.
namespace azrans {
    // Immutable format or lookup constant used by this implementation.
    constexpr uint32_t SCALE = 65536, LOWER = 1u << 23, UPPER = 1u << 31;


    // Read one unsigned pixel word in its original byte order.
    inline uint32_t pixel(View v, size_t i, int w, bool big) {
        if (w == 1)
            return v[i];

        return v[i + big] | (uint32_t(v[i + !big]) << 8);
    }


    // Encode a static entropy block.
    inline B pack(View v, int w, bool big) {
        check((w == 1 || w == 2) && !v.empty() && v.size() % w == 0 && v.size() <= 16 * MEBIBYTE);

        std::vector<Entry> table(w == 1 ? 256 : SCALE);
        uint32_t used = 0;

        for (size_t i = 0; i < v.size(); i += w)
            if (!table[pixel(v, i, w, big)].freq++)
                ++used;
        // Each observed symbol gets one slot. Distribute the rest by cumulative count.
        B out(4 + 4 * used);

        put(out, 0, used);

        size_t p = 4;
        U cumulative = 0;
        uint32_t start = 0, seen = 0;

        for (uint32_t k = 0; k < table.size(); ++k) {
            auto &ENTRY = table[k];

            if (!ENTRY.freq)
                continue;

            cumulative += ENTRY.freq;

            uint32_t end = ++seen + uint32_t(cumulative * (SCALE - used) / (v.size() / w));

            ENTRY = {start, end - start};
            put(out, p, k, 2);
            put(out, p + 2, ENTRY.freq - 1, 2);
            p += 4;
            start = end;
        }

        uint32_t state = LOWER;

        out.reserve(out.size() + v.size() + 4);

        for (size_t i = v.size(); i;) {
            i -= w;

            // Immutable symbol interval for this reverse coding step.
            const auto ENTRY = table[pixel(v, i, w, big)];

            while (state >= ENTRY.freq * 32768u) {
                out.push_back(uint8_t(state));
                state >>= 8;
            }

            state = ((state / ENTRY.freq) << 16) + (state % ENTRY.freq) + ENTRY.start;
        }

        p = out.size();
        out.resize(p + 4);
        put(out, p, state);

        return out;
    }


    // Decode and validate a static entropy block.
    inline B unpack(View in, U raw, int w, bool big) {
        check((w == 1 || w == 2) && raw && raw <= 16 * MEBIBYTE && raw % w == 0 && in.size() >= 12,
              "Invalid rANS dimensions");

        // Number of distinct symbols declared by the encoded block.
        const U SYMBOL_COUNT = read_int(in, 0);
        // Maximum legal symbol value plus one for this word width.
        const unsigned ALPHABET_SIZE = w == 1 ? 256 : SCALE;

        check(SYMBOL_COUNT && SYMBOL_COUNT <= ALPHABET_SIZE && SYMBOL_COUNT <= raw / w &&
                  SYMBOL_COUNT * 4 + 8 <= in.size(),
              "Invalid rANS table size");

        std::vector<Entry> table(ALPHABET_SIZE);
        std::vector<uint16_t> lookup(SCALE);
        uint32_t sum = 0, last = 0;
        size_t p = 4;

        for (U j = 0; j < SYMBOL_COUNT; ++j, p += 4) {
            uint32_t k = uint32_t(read_int(in, p, 2)), f = uint32_t(read_int(in, p + 2, 2)) + 1;

            check(k < ALPHABET_SIZE && (!j || k > last) && f <= SCALE - sum,
                  "Invalid rANS frequency");
            table[k] = {sum, f};
            std::fill_n(lookup.begin() + sum, f, uint16_t(k));
            sum += f;
            last = k;
        }

        check(sum == SCALE, "Incomplete rANS table");

        size_t pos = in.size() - 4;
        uint32_t state = uint32_t(read_int(in, pos));

        check(state >= LOWER && state < UPPER, "Invalid rANS state");

        B out(raw);

        for (size_t i = 0; i < raw; i += w) {
            uint32_t slot = state & 65535u, k = lookup[slot];

            if (w == 1)
                out[i] = uint8_t(k);
            else {
                out[i + big] = uint8_t(k);
                out[i + !big] = uint8_t(k >> 8);
            }

            auto e = table[k];

            state = e.freq * (state >> 16) + (slot - e.start);

            while (state < LOWER) {
                if (pos == p)
                    check(false, "Truncated rANS stream");

                state = (state << 8) | in[--pos];
            }
        }

        check(pos == p && state == LOWER, "Invalid rANS termination");

        return out;
    }
} // namespace azrans
