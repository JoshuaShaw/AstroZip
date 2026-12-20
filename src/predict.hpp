#pragma once
#include "rans.hpp"
namespace azpredict {


    // Codec 5/v1. Each independent block starts at its own row boundary.
    inline B residual(View v, U columns, int w, bool big, bool inverse) {
        check((w == 1 || w == 2) && columns && columns <= UINT32_MAX && v.size() % w == 0,
              "Invalid predictor shape");

        B out(v.size());
        U count = v.size() / w, mask = w == 1 ? 255 : 65535;

        for (U i = 0; i < count; i++) {
            U pred = 0;
            auto px = [&](U j) {
                return azrans::pixel(inverse ? View(out) : v, size_t(j * w), w, big);
            };

            if (i >= columns && i % columns)
                pred = (U(px(i - 1)) + px(i - columns) + 1) / 2;

            U value = (U(azrans::pixel(v, size_t(i * w), w, big)) +
                       (inverse ? pred : ((mask + 1) - pred))) &
                      mask;

            if (w == 1)
                out[i] = uint8_t(value);
            else {
                out[i * 2 + big] = uint8_t(value);
                out[i * 2 + !big] = uint8_t(value >> 8);
            }
        }

        return out;
    }


    // Apply or invert an exact zero-bit shift and reject restoration overflow.
    inline B scale(View v, int w, bool big, unsigned shift, bool inverse) {
        B out(v.size());
        unsigned mask = w == 1 ? 255 : 65535;

        for (size_t i = 0; i < v.size(); i += w) {
            unsigned x = azrans::pixel(v, i, w, big);

            if (inverse)
                check(x <= (mask >> shift), "Predictor word overflow");

            x = inverse ? x << shift : x >> shift;

            if (w == 1)
                out[i] = uint8_t(x);
            else {
                out[i + big] = uint8_t(x);
                out[i + !big] = uint8_t(x >> 8);
            }
        }

        return out;
    }


    // Encode exact shifted pixel residuals.
    inline B pack(View v, U columns, int w, bool big) {
        check((w == 1 || w == 2) && v.size() % w == 0);

        unsigned bits = 0;

        for (size_t i = 0; i < v.size(); i += w)
            bits |= azrans::pixel(v, i, w, big);

        unsigned shift = 0;

        while (shift < unsigned(8 * w - 1) && !(bits & (1u << shift)))
            ++shift;

        auto a = scale(v, w, big, shift, false);
        auto r = residual(a, columns, w, big, false);
        auto p = azrans::pack(r, w, big);
        B out(5);

        put(out, 0, columns);
        out[4] = uint8_t(shift);
        out.insert(out.end(), p.begin(), p.end());

        return out;
    }


    // Restore and validate original pixel words.
    inline B unpack(View v, U raw, int w, bool big) {
        check((w == 1 || w == 2) && v.size() > 5, "Short predictor payload");

        U cols = read_int(v, 0);
        unsigned shift = v[4];

        check(shift < unsigned(w * 8), "Invalid predictor shift");

        auto r = azrans::unpack(v.subspan(5), raw, w, big);
        auto a = residual(r, cols, w, big, true);

        return scale(a, w, big, shift, true);
    }
} // namespace azpredict
