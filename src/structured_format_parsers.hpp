#pragma once
#include "xml_info.hpp"


// Validate XISF metadata and supported embedded image payloads.
Plan xisf_plan(Reader &r) {
    auto b = r.get(0, 16);

    check(str(b, 0, 8) == "XISF0100", "Invalid XISF signature", 3);

    U len = read_int(b, 8);

    check(len && len <= 16 * MEBIBYTE, "Invalid XISF header size", 3);

    auto xml = r.get(16, len);
    XmlInfo x;

    x.total = r.length;
    x.min_offset = 16 + len;

    auto parser = XML_ParserCreate(nullptr);

    if (!parser)
        throw std::bad_alloc();

    XML_SetUserData(parser, &x);
    XML_SetStartDoctypeDeclHandler(parser, [](void *d, const char *, const char *, const char *,
                                              int) { static_cast<XmlInfo *>(d)->invalid = true; });
    XML_SetElementHandler(
        parser,
        [](void *d, const char *tag, const char **attrs) {
            auto &x = *static_cast<XmlInfo *>(d);

            try {
                if (!x.root) {
                    x.invalid = string(tag) != "xisf";
                    x.root = true;
                }

                if (string(tag) != "Image")
                    return;

                if (x.image)
                    x.compressed = true;

                x.image = true;

                std::map<string, string> a;

                for (int i = 0; attrs[i]; i += 2)
                    a[attrs[i]] = attrs[i + 1];

                if (a.count("compression"))
                    x.compressed = true;

                auto s = a["location"];

                if (!s.starts_with("attachment:")) {
                    if (s.starts_with("inline:") || s == "embedded")
                        x.compressed = true;
                    else
                        x.external = true;

                    return;
                }

                auto j = s.find(':', 11);

                check(j != string::npos);
                x.off = number(s.substr(11, j - 11));
                x.n = number(s.substr(j + 1));
                check(x.off >= x.min_offset && x.n && add(x.off, x.n) <= x.total);

                auto f = a["sampleFormat"];

                x.fp = f.starts_with("Float");
                x.big = a["byteOrder"] == "big";

                if (f == "UInt16")
                    x.w = 2;
                else if (f == "UInt32" || f == "Float32")
                    x.w = 4;
                else if (f == "Float64")
                    x.w = 8;
                else if (f != "UInt8")
                    x.compressed = true;

                auto g = a["geometry"];
                U dim = x.w;

                if (!x.compressed) {
                    std::istringstream parts(g);

                    while (std::getline(parts, s, ':'))
                        dim = mul(dim, number(s));

                    check(!g.empty() && dim == x.n);
                }
            } catch (...) {
                x.invalid = true;
            }
        },
        nullptr);

    int ok = XML_Parse(parser, (char *)xml.data(), int(len), 1);

    XML_ParserFree(parser);
    check(ok && x.root && x.image && !x.invalid && !x.external, "Invalid or external XISF image",
          3);

    if (x.off || x.n)
        check(x.off >= 16 + len && x.n && add(x.off, x.n) <= r.length,
              "XISF attachment out of range", 3);

    if (x.compressed)
        return stored(4);

    check(x.off && x.n);

    Plan p{4, {{0, {}}, {x.off, {x.w, x.big, !x.fp, false}}}};

    if (x.off + x.n < r.length)
        p.regions.push_back({x.off + x.n, {}});

    return p;
}


// Validate TIFF directories and locate supported strips or tiles.
Plan tiff_plan(Reader &r) {
    auto b = r.get(0, 8);
    string s = str(b, 0, 2);
    bool be = s == "MM";

    check(be || s == "II", "Invalid TIFF byte order", 3);

    auto get = [&](U i, int n) { return read_int(r.get(i, n), 0, n, be); };
    U ver = get(2, 2);

    check(ver == 42 || ver == 43, "Invalid TIFF version", 3);

    int w = ver == 42 ? 4 : 8, c = w == 4 ? 2 : 8, entry = 4 + 2 * w;

    if (w == 8)
        check(get(4, 2) == 8 && !get(6, 2));

    U off = get(w, w);

    check(off, "TIFF has no directory", 3);

    bool compressed = false;
    int elem = 1;
    std::set<U> seen;

    while (off) {
        check(seen.insert(off).second, "TIFF directory cycle", 3);

        U count = get(off, c);

        check(count <= 65535 && add(add(off, c + w), mul(count, entry)) <= r.length);

        std::map<int, std::vector<U>> tags;

        for (U i = 0; i < count; i++) {
            U j = off + c + i * entry, tag = get(j, 2), ty = get(j + 2, 2), n = get(j + 4, w);

            if (tag != 256 && tag != 257 && tag != 258 && tag != 259 && tag != 273 && tag != 279 &&
                tag != 324 && tag != 325)
                continue;

            int sz = ty == 3 ? 2 : ty == 4 ? 4 : ty == 16 ? 8 : 0;

            if (!sz)
                return stored(5);

            check(n && n <= 1000000);

            U start = j + 4 + w;

            if (n * sz > U(w))
                start = get(start, w);

            auto data = r.get(start, n * sz);

            for (U k = 0; k < n; k++)
                tags[int(tag)].push_back(read_int(data, k * sz, sz, be));
        }

        check(tags.count(256) && tags.count(257) && tags[256][0] && tags[257][0],
              "Invalid TIFF dimensions", 3);

        if (tags.count(259) && tags[259][0] != 1)
            compressed = true;

        if (tags.count(258) && tags[258][0] == 16)
            elem = 2;

        int base = tags.count(273) ? 273 : 324;
        auto &starts = tags[base];
        auto &sizes = tags[base == 273 ? 279 : 325];

        check(!starts.empty() && starts.size() == sizes.size(), "Missing TIFF strips or tiles", 3);

        for (size_t i = 0; i < starts.size(); i++)
            check(add(starts[i], sizes[i]) <= r.length, "Truncated TIFF", 3);

        off = get(off + c + count * entry, w);
    }

    return compressed ? stored(5) : Plan{5, {{0, {elem, be, false, false}}}};
}


// Inspect file content and build the corresponding compression plan.
Plan classify(const Path &p) {
    Reader r(p);

    check(r.length, "Empty input", 3);

    switch (family(p)) {
        case 1:
            return fits_plan(r);
        case 2:
            return ser_plan(r);
        case 3:
            return avi_plan(r);
        case 4:
            return xisf_plan(r);
        case 5:
            return tiff_plan(r);
        default:
            throw Failure("Unsupported extension", 1);
    }
}
