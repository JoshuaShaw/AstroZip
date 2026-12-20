#pragma once
#include "mode.hpp"


// Transpose pixel bytes and bits reversibly within bounded groups.
B shuffle(View in, int w, bool inverse) {
    B out(in.size());

    for (size_t start = 0; start < in.size(); start += 8192) {
        size_t count = std::min<size_t>(8192, in.size() - start);
        size_t groups = count / (8 * w);

        for (int j = 0; j < w; j++)
            for (size_t k = 0; k < groups; k++) {
                uint64_t bits = 0;
                auto pos = [&](int i) {
                    return start + (inverse ? (j * 8 + i) * groups + k : (8 * k + i) * w + j);
                };

                for (int i = 0; i < 8; i++)
                    bits |= U(in[pos(i)]) << (8 * i);
                // This three-stage transpose also appears in Bitshuffle's TRANS_BIT_8X8.
                // Conservatively retain its MIT notice: licenses/bitshuffle-MIT.txt.
                // Copyright (c) 2014 Kiyoshi Masui (kiyo@physics.ubc.ca).
                // See docs/Source-Provenance.md; this does not assert an import history.
                for (auto [shift, mask] : {std::pair{7, 0x00aa00aa00aa00aaULL},
                                           {14, 0x0000cccc0000ccccULL},
                                           {28, 0x00000000f0f0f0f0ULL}}) {
                    auto d = (bits ^ (bits >> shift)) & mask;

                    bits ^= d ^ (d << shift);
                }

                for (int i = 0; i < 8; i++)
                    out[start + (inverse ? (8 * k + i) * w + j : (j * 8 + i) * groups + k)] =
                        uint8_t(bits >> (8 * i));
            }

        std::copy(in.begin() + start + groups * 8 * w, in.begin() + start + count,
                  out.begin() + start + groups * 8 * w);
    }

    return out;
}


// Compress a byte span with the configured Zstd level.
B zpack(View in) {
    B b(ZSTD_compressBound(in.size()));
    auto n = ZSTD_compress(b.data(), b.size(), in.data(), in.size(), 3);

    check(!ZSTD_isError(n), "Zstd encoding failed", 5);
    b.resize(n);

    return b;
}


// Encode or decode CFITSIO Rice words with the specified byte order.
template <class T> B rice(View in, U raw, bool big, bool decode) {
    using Q = std::make_unsigned_t<T>;

    int n = int(raw / sizeof(T));
    std::vector<T> words(n);
    bool swap = big != (std::endian::native == std::endian::big);
    auto flip = [&] {
        if (swap)
            for (T &x : words) {
                auto p = (uint8_t *)&x;

                std::reverse(p, p + sizeof(x));
            }
    };

    if (!decode) {
        memcpy(words.data(), in.data(), raw);
        flip();

        B out(2 * raw + 1024);
        int size = int(out.size()), got;

        if constexpr (sizeof(T) == 1)
            got = fits_rcomp_byte(words.data(), n, out.data(), size, 32);

        if constexpr (sizeof(T) == 2)
            got = fits_rcomp_short(words.data(), n, out.data(), size, 32);

        if constexpr (sizeof(T) == 4)
            got = fits_rcomp(words.data(), n, out.data(), size, 32);

        check(got > 0 && got <= size, "Rice encode failed", 5);
        out.resize(got);

        return out;
    }

    B padded(in.begin(), in.end());

    padded.resize(in.size() + 256);

    int rc = -1;
    auto dest = reinterpret_cast<Q *>(words.data());

    if constexpr (sizeof(T) == 1)
        rc = fits_rdecomp_byte(padded.data(), int(in.size()), dest, n, 32);

    if constexpr (sizeof(T) == 2)
        rc = fits_rdecomp_short(padded.data(), int(in.size()), dest, n, 32);

    if constexpr (sizeof(T) == 4)
        rc = fits_rdecomp(padded.data(), int(in.size()), dest, n, 32);

    check(rc == 0, "Rice decode failed");
    flip();

    B out(raw);

    memcpy(out.data(), words.data(), raw);

    return out;
}


// Dispatch a Rice operation to the supported word-width implementation.
B rice_data(View v, U raw, int w, bool big, bool decode) {
    if (w == 1)
        return rice<signed char>(v, raw, false, decode);

    if (w == 2)
        return rice<short>(v, raw, big, decode);

    return rice<int>(v, raw, big, decode);
}


// Apply one selected block compression transform.
B transform(View v, int codec, Mode m) {
    if (codec == 5)
        return azpredict::pack(v, m.columns, m.w, m.big);

    if (codec == 4)
        return azrans::pack(v, m.w, m.big);

    if (codec == 3)
        return rice_data(v, v.size(), m.w, m.big, false);

    if (codec == 2)
        return zpack(shuffle(v, m.w, false));

    return zpack(v);
}
