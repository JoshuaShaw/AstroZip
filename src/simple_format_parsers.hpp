#pragma once

#include "archive.hpp"


// Map supported filename extensions to their format identifiers.
int family(const Path &p) {
    // Immutable format or lookup constant used by this implementation.
    static const std::map<string, int> EXTENSION_TYPES = {{".fits", 1}, {".fit", 1}, {".fts", 1},
                                                          {".ser", 2},  {".avi", 3}, {".xisf", 4},
                                                          {".tif", 5},  {".tiff", 5}};
    auto i = EXTENSION_TYPES.find(lower(name(p.extension())));

    return i == EXTENSION_TYPES.end() ? 0 : i->second;
}
// Immutable format or lookup constant used by this implementation.
constexpr Mode STORE_MODE{1, false, false, true};


// Create a STORE-only plan for trusted but already-compressed data.
Plan stored(int type) {
    return {type, {{0, STORE_MODE}}};
}


// Remove surrounding ASCII whitespace from parsed format fields.
string trim(string s) {
    auto i = s.find_first_not_of(" \r\t\n");

    if (i == string::npos)
        return "";

    return s.substr(i, s.find_last_not_of(" \r\t\n") - i + 1);
}


// Parse an unsigned decimal field and reject trailing or invalid characters.
U number(string s, int code = 3) {
    U v = 0;
    auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), v);

    check(ec == std::errc{} && end == s.data() + s.size(), "Invalid integer " + s, code);

    return v;
}


// Validate FITS structure and identify supported integer image regions.
Plan fits_plan(Reader &r) {
    Plan p{1, {}};
    U off = 0;
    bool first = true, compressed = false;

    while (off < r.length) {
        U start = off;
        bool done = false;
        std::map<string, string> cards;

        while (!done) {
            check(off - start < 16 * MEBIBYTE, "FITS header too long", 3);

            auto b = r.get(off, 2880);

            off += 2880;

            for (int j = 0; j < 2880; j += 80) {
                string key = trim(str(b, j, 8));

                if (j == 0 && start == off - 2880)
                    check(key == (first ? "SIMPLE" : "XTENSION"), "Invalid FITS signature", 3);

                if (key == "END") {
                    done = true;
                    break;
                }

                if (b[j + 8] == '=') {
                    auto val = str(b, j + 10, 70);

                    cards[key] = trim(val.substr(0, val.find('/')));
                }
            }
        }

        if (first)
            check(cards["SIMPLE"] == "T", "Unsupported FITS signature", 3);

        first = false;

        auto bits = cards["BITPIX"];
        bool fp = bits.starts_with("-");
        U width = number(fp ? bits.substr(1) : bits), axes = number(cards["NAXIS"]);

        check((width == 8 || width == 16 || width == 32 || width == 64) && (!fp || width >= 32) &&
                  axes <= 999,
              "Invalid FITS shape", 3);

        U size = axes ? 1 : 0;

        for (U i = 1; i <= axes; i++) {
            U dim = number(cards["NAXIS" + std::to_string(i)]);

            if (i == 1 && dim == 0 && cards["GROUPS"] == "T")
                continue;

            size = mul(size, dim);
        }

        U pc = cards.count("PCOUNT") ? number(cards["PCOUNT"]) : 0,
          gc = cards.count("GCOUNT") ? number(cards["GCOUNT"]) : 1;

        check(gc > 0);
        size = mul(mul(add(size, pc), gc), width / 8);

        if (cards["ZIMAGE"] == "T" || cards["ZTABLE"] == "T")
            compressed = true;

        p.regions.push_back({start, {}});

        if (size) {
            U columns = 0;

            if (!fp && width <= 16 && axes >= 2 && !pc && gc == 1 && cards.count("XTENSION") == 0 &&
                cards["GROUPS"] != "T")
                columns = number(cards["NAXIS1"]);

            p.regions.push_back({off, {int(width / 8), true, !fp, false, columns}});
        }

        U end = add(off, size);

        off = add(end, (2880 - end % 2880) % 2880);
        check(off <= r.length, "FITS data or padding truncated", 3);

        if (end != off)
            p.regions.push_back({end, {}});
    }

    return compressed ? stored(1) : p;
}


// Validate SER dimensions and identify frame data and optional timestamps.
Plan ser_plan(Reader &r) {
    auto b = r.get(0, 178);

    check(str(b, 0, 14) == "LUCAM-RECORDER", "SER signature mismatch", 3);

    U color = read_int(b, 18), endian = read_int(b, 22), width = read_int(b, 26),
      height = read_int(b, 30), depth = read_int(b, 34), frames = read_int(b, 38);

    check(width && height && depth && frames, "Empty SER dimensions", 3);

    if ((color != 0 && (color < 8 || color > 11) && (color < 16 || color > 19) && color != 100 &&
         color != 101) ||
        depth > 16 || endian > 1)
        return stored(2);

    U w = depth <= 8 ? 1 : 2;
    U end = add(178, mul(mul(width, height), mul(frames, w * (color >= 100 ? 3 : 1))));

    check(r.length == end || r.length == add(end, mul(8, frames)),
          "SER size does not match frame count", 3);

    Plan p{2, {{0, {}}, {178, {int(w), endian == 1, true, false}}}};

    if (end < r.length)
        p.regions.push_back({end, {}});

    return p;
}


// Validate supported AVI structure and choose STORE or integer processing.
Plan avi_plan(Reader &r) {
    bool video = false, compressed = false, frames = false;
    int width = 1;
    std::function<void(U, U, int)> walk = [&](U off, U end, int depth) {
        check(depth < 20, "AVI nesting too deep", 3);

        while (off < end) {
            auto b = r.get(off, 8);
            string id = str(b, 0, 4);
            U n = read_int(b, 4), data = off + 8;

            check(n <= end - data && data <= end, "Invalid AVI chunk", 3);

            if (id == "LIST") {
                check(n >= 4);
                walk(data + 4, data + n, depth + 1);
            } else if (id == "strh") {
                check(n >= 8);
                video = str(r.get(data, 4), 0, 4) == "vids";
            } else if (id == "strf" && video) {
                if (n < 40)
                    compressed = true;
                else {
                    auto h = r.get(data, 40);
                    auto tag = str(h, 16, 4);

                    if (read_int(h, 16) && tag != "Y800" && tag != "Y8  " && tag != "Y16 " &&
                        tag != "YUY2" && tag != "UYVY" && tag != "DIB " && tag != "RAW ")
                        compressed = true;

                    if (tag == "Y16 ")
                        width = 2;
                }
            } else if (id.substr(2) == "db" || id.substr(2) == "dc") {
                frames = true;

                if (id.substr(2) == "dc")
                    compressed = true;
            }

            off = add(data, n + (n % 2));
            check(off <= end, "AVI missing padding", 3);
        }
    };
    U off = 0;

    while (off < r.length) {
        auto b = r.get(off, 12);
        U n = read_int(b, 4);

        check(str(b, 0, 4) == "RIFF" && str(b, 8, 4) == (off ? "AVIX" : "AVI ") && n >= 4 &&
                  n <= r.length - off - 8,
              "Invalid AVI RIFF", 3);
        walk(off + 12, off + 8 + n, 0);
        off += 8 + n + (n % 2);
    }

    check(frames && off == r.length, "AVI lacks frames", 3);

    return compressed ? stored(3) : Plan{3, {{0, {width, false, true, false}}}};
}
