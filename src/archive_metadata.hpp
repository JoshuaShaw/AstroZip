#pragma once
#include "meta.hpp"


// Create the container header, required features and retained native metadata.
B make_header(const Path &p, const State &st, int type, bool allow_rans) {
    auto file = p.filename().native();
    U bytes = file.size() * sizeof(Path::value_type);
    B b(64 + 40 + 10 + bytes);

    magic(b, 0, "ASTROZIP");
    put(b, 8, 1, 2);
    put(b, 12, b.size());
    put(b, 16, st.size, 8);

    if (allow_rans) {
        put(b, 10, 2, 2);
        put(b, 32, 3, 8);
    }

    put(b, 24, type, 2);
    b[26] = b[27] = 1;
    put(b, 48, BLOCK_SIZE);
    put(b, 64, 2, 2);
    put(b, 68, 32);
    put(b, 72, st.birth, 8);
    put(b, 80, st.modified, 8);
    put(b, 88, st.mode);
    put(b, 92, st.attr);
    put(b, 96, st.valid);
    put(b, 100, st.os);
    put(b, 104, 1, 2);
    put(b, 108, bytes + 2);
    put(b, 112, sizeof(Path::value_type) == 2 ? 2 : 0, 2);
    memcpy(b.data() + 114, file.data(), bytes);
    put(b, 60, crc(b));

    return b;
}


// Validate archive metadata and index bounds before reading block payloads.
Meta inspect(Reader &r) {
    Meta a;

    check(r.length >= 293, "Archive too short");

    B first = r.get(0, 64);

    check(str(first, 0, 8) == "ASTROZIP", "Foreign .az or damaged magic", 3);

    U h = read_int(first, 12);

    check(h >= 64 && h <= MEBIBYTE && h <= r.length - 229, "Invalid header length");

    auto &b = a.header;

    b = r.get(0, h);
    crc_check(b, 60);
    check(read_int(b, 8, 2) == 1 && b[26] == 1 && b[27] == 1 && !read_int(b, 28) &&
              read_int(b, 32, 8) <= 3 && !read_int(b, 52, 8),
          "Unsupported version or feature");
    a.size = read_int(b, 16, 8);
    a.type = int(read_int(b, 24, 2));
    check(a.size && a.size <= INT64_MAX && read_int(b, 48) && read_int(b, 48) <= 16 * MEBIBYTE &&
          a.type >= 1 && a.type <= 5);

    std::set<int> seen;

    for (U i = 64; i < h;) {
        int kind = int(read_int(b, i, 2));
        U flags = read_int(b, i + 2, 2), n = read_int(b, i + 4);

        i += 8;
        check(seen.insert(kind).second && flags <= 1 && n <= h - i, "Invalid TLV");

        if (kind == 2) {
            check(n == 32);
            a.attributes = B(b.begin() + i, b.begin() + i + n);
            check(read_int(b, i + 16) <= 0777 && read_int(b, i + 20) <= 3 &&
                  read_int(b, i + 24) <= 15);
        } else if (kind == 1) {
            check(n >= 3 && n <= 65535 && read_int(b, i, 2) <= 2);

            int step = read_int(b, i, 2) == 2 ? 2 : 1;

            check(n % step == 0);

            for (U j = 2; j < n; j += step)
                check(read_int(b, i + j, step) > 0);
        } else if (kind == 3)
            check(n > 0 && n <= 255);
        else
            check(!flags, "Unsupported required TLV");

        i += n;
    }

    a.end = r.length - 160;

    auto &f = a.footer;

    f = r.get(a.end, 160);
    crc_check(f, 148);
    check(str(f, 152, 8) == "AZIPEND!" && read_int(f, 144) == 160 &&
              read_int(f, 0) == read_int(b, 8) && read_int(f, 4) <= 1 &&
              read_int(f, 8, 8) == a.size && read_int(f, 16, 8) == r.length,
          "Invalid footer");
    a.count = read_int(f, 24, 8);
    a.idx = read_int(f, 32, 8);

    U is = add(24, mul(a.count, 24));

    check(a.count && a.count <= a.size && read_int(f, 40, 8) == is && add(a.idx, is) == a.end &&
              a.idx >= add(h, mul(a.count, 45)) && a.size <= mul(a.count, read_int(b, 48)),
          "Invalid index bounds");

    auto ix = r.get(a.idx, 24);

    check(str(ix, 0, 8) == "AZINDEX1" && read_int(ix, 8, 8) == a.count && read_int(ix, 16) == 24,
          "Invalid index");

    return a;
}


// Set footer flags and calculate the complete container digest and footer CRC.
B seal(B f, Hash prefix, unsigned flags) {
    put(f, 4, flags);
    put(f, 148, 0);
    std::fill(f.begin() + 112, f.begin() + 144, 0);
    prefix.feed(f);
    copy_to(f, 112, prefix.digest());
    put(f, 148, crc(f));

    return f;
}
