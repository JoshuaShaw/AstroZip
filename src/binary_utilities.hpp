#pragma once
#include "crc_utilities.hpp"


// Throw the requested failure code when an invariant is not satisfied.
void check(bool good, string msg = "Integrity check failed", int code = 6) {
    if (!good)
        throw Failure(msg, code);
}


// Stop at a cancellation checkpoint after a signal is received.
void cancel() {
    check(!g_interrupted, "Interrupted", 2);
#ifdef _WIN32
    check(!g_gui_cancel_event || WaitForSingleObject(g_gui_cancel_event, 0) != WAIT_OBJECT_0,
          "Interrupted", 2);
#endif
}


// Convert a native filesystem path to UTF-8 for diagnostics.
string name(const Path &p) {
    auto s = p.u8string();

    return string(s.begin(), s.end());
}


// Lowercase ASCII option and extension characters without changing other bytes.
string lower(string s) {
    for (char &c : s)
        if (c >= 'A' && c <= 'Z')
            c += 32;

    return s;
}


// Add unsigned sizes while rejecting integer overflow.
U add(U a, U b) {
    check(b <= UINT64_MAX - a, "Size overflow");

    return a + b;
}


// Multiply unsigned sizes while rejecting integer overflow.
U mul(U a, U b) {
    check(!b || a <= UINT64_MAX / b, "Size overflow");

    return a * b;
}


// Read a bounded unsigned integer in the specified byte order.
U read_int(View b, size_t p, int n = 4, bool big = false) {
    check(p <= b.size() && size_t(n) <= b.size() - p, "Short field");

    U v = 0;

    for (int i = 0; i < n; i++)
        v |= U(b[p + (big ? n - 1 - i : i)]) << (8 * i);

    return v;
}


// Write an unsigned integer into a bounded little-endian field.
void put(B &b, size_t p, U value, int n = 4) {
    check(p + n <= b.size());

    for (int i = 0; i < n; i++)
        b[p + i] = uint8_t(value >> (8 * i));
}


// Copy bytes into a bounded destination field.
void copy_to(B &b, size_t p, View v) {
    check(p + v.size() <= b.size());
    std::copy(v.begin(), v.end(), b.begin() + p);
}


// Write a fixed format marker into an allocated buffer.
void magic(B &b, size_t p, string s) {
    std::copy(s.begin(), s.end(), b.begin() + p);
}


// Read a bounded byte range as a string.
string str(View b, size_t i, size_t n) {
    check(i <= b.size() && n <= b.size() - i, "Short string");

    return string((const char *)b.data() + i, n);
}


// Validate a metadata CRC after temporarily zeroing its checksum field.
void crc_check(B &b, int p) {
    auto v = read_int(b, p);

    put(b, p, 0);
    check(crc(b) == v, "Metadata CRC mismatch");
    put(b, p, v);
}
