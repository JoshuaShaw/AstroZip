#pragma once
#include "encoded.hpp"


// Select an applicable codec and construct a checked block header and payload.
Encoded encode(B data, Mode m, U offset) {
    cancel();

    U r = data.size();
    unsigned rawcrc = crc(data);

    if (r % m.w)
        m = Mode{};

    int id = 0;

    if (!m.store) {
        auto sample = View(data).first(std::min<U>(65536, r));
        U best = UINT64_MAX;

        for (int c : {1, 2, 3, 4}) {
            if (c == 4 && (!m.integer || m.w > 2 || r < 1024))
                continue;

            if ((c == 2 && m.w == 1) || (c == 3 && (!m.integer || m.w > 4 || r < 64)))
                continue;

            U n = transform(sample, c, m).size();

            if (!id || n * 103 < best * 100) {
                best = n;
                id = c;
            }
        }

        if (m.integer && m.w <= 2 && m.columns && r / m.w >= 2 * m.columns) {
            auto image_sample = View(data).first(std::min<U>(MEBIBYTE, r));

            if (image_sample.size() / m.w >= 2 * m.columns) {
                U base = transform(image_sample, id, m).size();
                U prediction = transform(image_sample, 5, m).size();

                if (prediction * 101 < base * 100)
                    id = 5;
            }
        }

        B candidate = transform(data, id, m);

        if (candidate.size() < r)
            data.swap(candidate);
        else
            id = 0;
    }

    B b(44);

    put(b, 0, r, 8);
    put(b, 8, data.size(), 8);
    put(b, 16, id, 2);
    b[18] = 1;
    b[19] = uint8_t(id < 2 ? 1 : m.w);
    put(b, 20, (id == 3 || id == 4 || id == 5) && m.big && m.w > 1);
    put(b, 24, id ? crc(data) : rawcrc);
    put(b, 28, rawcrc);
    magic(b, 32, "AZBK");
    put(b, 36, offset, 8);

    return {std::move(b), std::move(data)};
}


// Restore a block and verify its complete raw CRC.
B decode(View h, B payload) {
    int id = int(read_int(h, 16, 2)), w = h[19];
    U n = read_int(h, 0, 8);
    B out;

    if (!id)
        out = std::move(payload);
    else if (id == 5)
        out = azpredict::unpack(payload, n, w, h[20]);
    else if (id == 4)
        out = azrans::unpack(payload, n, w, h[20]);
    else if (id == 3)
        out = rice_data(payload, n, w, h[20], true);
    else {
        check(ZSTD_getFrameContentSize(payload.data(), payload.size()) == n &&
                  ZSTD_findFrameCompressedSize(payload.data(), payload.size()) == payload.size() &&
                  !ZSTD_getDictID_fromFrame(payload.data(), payload.size()),
              "Bad Zstd frame");
        out.resize(n);
        check(ZSTD_decompress(out.data(), n, payload.data(), payload.size()) == n,
              "Zstd decode failed");

        if (id == 2)
            out = shuffle(out, w, true);
    }

    check(crc(out) == read_int(h, 28), "Decoded CRC mismatch");

    return out;
}
