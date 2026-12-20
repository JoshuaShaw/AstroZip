#include "archive.hpp"
#include "pending.hpp"


// Initialize cancellation and run the requested command with stable exit codes.
int main() {
    {
        // A ready later file must publish without waiting for an earlier file.
        std::promise<std::unique_ptr<Temp>> slow, fast;
        std::deque<Pending> pending;
        check(!ready_pending(pending), "Empty pending queue");
        pending.push_back({nullptr, slow.get_future()});
        pending.push_back({nullptr, fast.get_future()});
        check(!ready_pending(pending), "Unfinished work selected");
        fast.set_value(nullptr);
        check(ready_pending(pending) == 1, "Later completion blocked by earlier work");
        slow.set_value(nullptr);
        check(ready_pending(pending) == 0, "First ready completion not selected");
    }
    {
        // A failing native write must preserve the original Failure code through ostream.
        Temp temporary(fs::temp_directory_path() / "astrozip-native-write-test");
        NativeOutput native(temporary.p);
#ifdef _WIN32
        CloseHandle(native.handle);
        native.handle = INVALID_HANDLE_VALUE;
#else
        ::close(native.handle);
        native.handle = -1;
#endif
        std::ostream stream(&native);
        stream.exceptions(std::ios::badbit | std::ios::failbit);
        bool rejected = false;
        try {
            stream.write("x", 1);
        } catch (const Failure &failure) {
            rejected = failure.code == 7;
        }
        check(rejected, "Native write error was hidden by the stream adapter");
    }

    {
        // Cancellation must retain its dedicated exit code through the native stream adapter.
        Temp temporary(fs::temp_directory_path() / "astrozip-native-cancel-test");
        NativeOutput native(temporary.p);
        std::ostream stream(&native);
        stream.exceptions(std::ios::badbit | std::ios::failbit);
        bool interrupted = false;
        g_interrupted = 1;
        try {
            stream.write("x", 1);
        } catch (const Failure &failure) {
            interrupted = failure.code == 2;
        }
        g_interrupted = 0;
        check(interrupted, "Native output lost the cancellation exit code");
    }

    {
        // Instruction dispatch must exactly match the portable CRC at every alignment and tail.
        std::mt19937 generator(371);
        B buffer(1048640);
        for (auto &byte : buffer)
            byte = static_cast<uint8_t>(generator());
        for (size_t offset = 0; offset < 16; ++offset) {
            for (size_t count = 0; count < 128; ++count) {
                auto bytes = View(buffer).subspan(offset, count);
                check(crc(bytes) == crc_portable(bytes), "CRC backend mismatch");
            }
            for (size_t count : {255u, 256u, 257u, 1023u, 1024u, 65535u, 65536u, 1048583u}) {
                auto bytes = View(buffer).subspan(offset, count);
                check(crc(bytes) == crc_portable(bytes), "CRC backend boundary mismatch");
            }
        }
        B known{'1', '2', '3', '4', '5', '6', '7', '8', '9'};
        check(crc(known) == 0xe3069283u, "CRC32C standard vector");
        g_force_portable_crc = true;
        check(crc(known) == 0xe3069283u, "Forced portable CRC");
        g_force_portable_crc = false;
    }
    {
        // File scheduling uses the byte-weighted workload and leaves large SER batches modest.
        Opt options;
        options.threads = 32;
        options.memory = 4096 * MEBIBYTE;
        check(automatic_file_jobs(options, std::vector<U>(8, 32 * MEBIBYTE)) == 4,
              "Medium-file auto concurrency");
        check(automatic_file_jobs(options, std::vector<U>(8, 2048 * MEBIBYTE)) == 2,
              "Large-file auto concurrency");
        check(automatic_file_jobs(options, std::vector<U>(64, MEBIBYTE)) == 16,
              "Tiny-file auto concurrency");
        check(automatic_file_jobs(options, {32 * MEBIBYTE}) == 1, "Single file limit");
        std::vector<U> mixed(64, 65536);
        mixed.push_back(2048 * MEBIBYTE);
        check(automatic_file_jobs(options, mixed) == 2, "Byte-weighted mixed workload");
        options.memory = 64 * MEBIBYTE;
        check(automatic_file_jobs(options, mixed) == 1, "Auto memory cap");
        Pool pool(4, 4096 * MEBIBYTE);
        pool.active_files = 6;
        check(pool.block_window(32) == 11, "Block prefetch must round upward");
        pool.active_files = 1;
        check(pool.block_window(32) == 64, "Last file must reclaim block slots");
        Pool limited(1, 64 * MEBIBYTE);
        limited.active_files = 1;
        check(limited.block_window(32, 16 * MEBIBYTE) == 1, "Prefetch must respect block memory");
    }

    check(format_size(1) == "1.0 B", "Single-byte display");
    check(format_size(9) == "9.0 B", "Single-digit display");
    check(format_size(99) == "99 B", "Two-digit display");
    check(format_size(999) == "1000 B", "Rounding across decimal boundary");
    check(format_size(1023) == "1000 B", "Four-digit integer rounding");
    check(format_size(10 * MEBIBYTE - 1) == "10 M", "No third significant digit");
    check(format_size(UINT64_MAX) == "16 E", "Maximum capacity without overflow");
    check(format_rate(1024, 1.0) == "1.0 K/s", "Measured rate");
    check(format_rate(1, 0.0) == "unknown", "Zero duration rejected");

    check(format_size(0) == "0 B", "Zero capacity format");
    check(format_size(MEBIBYTE) == "1.0 M", "Binary capacity format");
    check(format_size(1536) == "1.5 K", "Two significant digits");
    check(format_size(123456789) == "120 M", "Large capacity rounding");

    B abc{'a', 'b', 'c'};

    check(crc(abc) == 0x364b3fb7);

    std::ostringstream hex;

    for (auto x : hash_of(abc))
        hex << std::hex << std::setw(2) << std::setfill('0') << int(x);
    check(hex.str() == "6437b3ac38465133ffb63b75273a8db548c558465d79db03fd359c6cd5bd9d85");

    B v{1, 0, 2, 0, 4, 0, 8, 0, 16, 0, 32, 0, 64, 0, 128, 0};

    check(shuffle(v, 2, false) == B{1, 2, 4, 8, 16, 32, 64, 128, 0, 0, 0, 0, 0, 0, 0, 0});

    std::mt19937 rng(20261214);
    B input{0, 1, 0, 1, 0, 1, 0, 1};
    B golden{2, 0, 0, 0, 0, 0, 255, 127, 1, 0, 255, 127, 0, 128, 42, 128, 0};

    check(azrans::pack(input, 1, false) == golden, "rANS golden encode");
    check(azrans::unpack(golden, 8, 1, false) == input, "rANS golden decode");

    auto reject = [](B b) {
        try {
            azrans::unpack(b, 8, 1, false);
        } catch (const Failure &) {
            return;
        }

        check(false, "Accepted malformed rANS");
    };

    for (size_t i = 0; i < golden.size(); ++i)
        reject(B(golden.begin(), golden.begin() + i));

    for (int i : {0, 5, 6, 9, 10, 16}) {
        auto bad = golden;

        bad[i] ^= 255;
        reject(bad);
    }

    auto duplicate = golden;

    duplicate[8] = 0;
    reject(duplicate);

    auto extra = golden;

    extra.insert(extra.begin() + 12, 0);
    reject(extra);

    auto missing = golden;

    missing.erase(missing.begin() + 12);
    reject(missing);
    for (int w : {1, 2})
        for (bool big : {false, true}) {
            for (int bits : {0, 8, 12, 14, 16}) {
                B b(131072 * w);

                for (size_t i = 0; i < b.size(); i += w) {
                    unsigned k = rng() & ((1u << bits) - 1);

                    b[i] = uint8_t(k);

                    if (w == 2)
                        b[i + 1] = uint8_t(k >> 8);
                }

                auto packed = azrans::pack(b, w, big);

                check(azrans::unpack(packed, b.size(), w, big) == b, "rANS round trip failed");
            }
        }

    B all(131072);

    for (unsigned i = 0; i < 65536; i++)
        put(all, i * 2, i, 2);

    check(azrans::unpack(azrans::pack(all, 2, false), all.size(), 2, false) == all);
    std::cout << "PASS rANS golden, malformed streams, both byte orders, all symbols\n";
    for (int w : {1, 2, 4, 8})
        for (int count : {1, 7, 8, 31, 32, 33, 256, 4097, 65539}) {
            B b(w * count);

            for (auto &x : b)
                x = uint8_t(rng());

            if (w > 1)
                check(shuffle(shuffle(b, w, false), w, true) == b);

            if (w <= 4)
                for (bool big : {false, true}) {
                    auto packed = rice_data(b, b.size(), w, big, false);

                    check(rice_data(packed, b.size(), w, big, true) == b, "Rice vector mismatch");
                }
        }
    for (U n : {262144ULL, 262145ULL, 1ULL << 32, 1ULL << 41}) {
        Samples s(n);
        U last = 0, total = 0;

        for (auto [off, len] : s.ranges) {
            check(off >= last);
            last = off + len;
            total += len;
        }
        check(last == n && total == 262144);
    }
    std::cout << "PASS CRC32C, BLAKE3, sample geometry, shuffle, Rice both endian orders\n";

    for (int w : {1, 2})
        for (bool big : {false, true})
            for (U cols : {1ULL, 17ULL, 4656ULL}) {
                B b(10003 * w);

                for (size_t i = 0; i < b.size(); i += w) {
                    unsigned value = unsigned((i / w) % 100) * 16;

                    if (w == 1)
                        b[i] = uint8_t(value);
                    else {
                        b[i + big] = uint8_t(value);
                        b[i + !big] = uint8_t(value >> 8);
                    }
                }

                auto packed = azpredict::pack(b, cols, w, big);

                check(azpredict::unpack(packed, b.size(), w, big) == b, "Predictor roundtrip");

                auto bad = packed;

                put(bad, 0, 0);

                bool rejected = false;

                try {
                    azpredict::unpack(bad, b.size(), w, big);
                } catch (const Failure &) {
                    rejected = true;
                }

                check(rejected, "Accepted zero predictor columns");
                bad = packed;
                bad[4] = 16;
                rejected = false;

                try {
                    azpredict::unpack(bad, b.size(), w, big);
                } catch (const Failure &) {
                    rejected = true;
                }

                check(rejected, "Accepted invalid shift");
            }
    std::cout << "PASS predictor both endian orders, partial rows, shift and malformed header\n";
}
