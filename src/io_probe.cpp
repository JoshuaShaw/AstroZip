#include "archive.hpp"
#include "native_input.hpp"
#include "command_line.hpp"


// Make contiguous archive ranges using only the bounded index, without pre-reading payloads.
std::vector<std::pair<U, U>> archive_ranges(const Path &path) {
    Reader reader(path);
    Meta meta = inspect(reader);
    U index_size = meta.end - meta.idx;
    check(index_size <= 256 * MEBIBYTE, "Index exceeds probe limit");
    B index = reader.get(meta.idx, index_size);
    crc_check(index, 20);
    std::vector<std::pair<U, U>> ranges{{0, meta.header.size()}};
    U expected = meta.header.size();
    for (U block = 0; block < meta.count; ++block) {
        U position = read_int(index, 24 + block * 24 + 8, 8);
        U next = block + 1 == meta.count ? meta.idx : read_int(index, 24 + (block + 1) * 24 + 8, 8);
        check(position == expected && next > position && next - position > 44 && next <= meta.idx &&
                  next - position - 44 <= 16 * MEBIBYTE,
              "Invalid probe block range");
        ranges.emplace_back(position, 44);
        ranges.emplace_back(position + 44, next - position - 44);
        expected = next;
    }
    ranges.emplace_back(meta.idx, index_size);
    ranges.emplace_back(meta.end, reader.length - meta.end);
    return ranges;
}


// Read the same bytes through a chosen backend and compare its full BLAKE3 digest.
B probe_case(const Path &path, const std::vector<std::pair<U, U>> &ranges, unsigned backend,
             unsigned repeat_index, const char *pattern) {
    // Backend labels are diagnostic output constants, independent of archive format.
    static constexpr const char *BACKENDS[] = {"ifstream", "native", "native_sequential"};
    report("IO_PROBE_START file=", name(path), " repeat=", repeat_index,
           " backend=", BACKENDS[backend], " pattern=", pattern);
    State before = state(path);
    size_t capacity = 0;
    for (auto [offset, count] : ranges) {
        check(offset <= before.size && count <= before.size - offset && count <= 256 * MEBIBYTE,
              "Invalid probe request");
        capacity = std::max(capacity, static_cast<size_t>(count));
    }
    B buffer(capacity);
    std::ifstream stream;
    std::unique_ptr<NativeInput> native;
    if (backend == 0) {
        stream.open(path, std::ios::binary);
        check(bool(stream), "Stream open failed", 5);
    } else {
        native = std::make_unique<NativeInput>(path, backend == 2);
    }

    Hash digest;
    U total = 0, io_ns = 0, hash_ns = 0, slowest_ns = 0, slowest_offset = 0, slowest_size = 0;
    U at = 0;
    auto started = std::chrono::steady_clock::now();
    for (auto [offset, count] : ranges) {
        cancel();
        auto io_started = std::chrono::steady_clock::now();
        auto data = std::span<uint8_t>(buffer).first(static_cast<size_t>(count));
        if (backend == 0) {
            if (at != offset)
                stream.seekg(static_cast<std::streamoff>(offset));
            stream.read(reinterpret_cast<char *>(data.data()), static_cast<std::streamsize>(count));
            check(bool(stream), "Stream read failed", 5);
        } else {
            native->read_into(offset, data);
        }
        U elapsed = elapsed_ns(io_started);
        io_ns += elapsed;
        if (elapsed > slowest_ns) {
            slowest_ns = elapsed;
            slowest_offset = offset;
            slowest_size = count;
        }
        auto hash_started = std::chrono::steady_clock::now();
        digest.feed(data);
        hash_ns += elapsed_ns(hash_started);
        at = offset + count;
        total += count;
    }
    double seconds =
        std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    unchanged(path, before);
    check(total == before.size, "Probe did not read the complete file");
    report("IO_PROBE file=", name(path), " repeat=", repeat_index, " backend=", BACKENDS[backend],
           " pattern=", pattern, " calls=", ranges.size(), " bytes=", format_size(total),
           " wall_s=", seconds, " io_s=", static_cast<double>(io_ns) / 1e9,
           " hash_s=", static_cast<double>(hash_ns) / 1e9, " speed=", format_rate(total, seconds),
           " max_io_s=", static_cast<double>(slowest_ns) / 1e9,
           " max_offset_bytes=", slowest_offset, " max_size_bytes=", slowest_size);
    return digest.digest();
}


// Probe one read-only file or a bounded selection of archives in a directory.
int run_probe(const Path &root, unsigned max_files, unsigned repeats) {
    std::vector<Path> paths;
    if (fs::is_regular_file(root)) {
        check(!fs::is_symlink(fs::symlink_status(root)), "Input links are not allowed", 3);
        paths.push_back(root);
    } else {
        check(fs::is_directory(root) && !fs::is_symlink(fs::symlink_status(root)), "Input missing",
              1);
        for (auto entry = fs::recursive_directory_iterator(root);
             entry != fs::recursive_directory_iterator(); ++entry) {
            cancel();
            bool link = entry->is_symlink();
#ifdef _WIN32
            link =
                link || (GetFileAttributesW(entry->path().c_str()) & FILE_ATTRIBUTE_REPARSE_POINT);
#endif
            if (link) {
                entry.disable_recursion_pending();
                continue;
            }
            if (entry->is_regular_file() && lower(name(entry->path().extension())) == ".az")
                paths.push_back(entry->path());
        }
        std::sort(paths.begin(), paths.end());
        if (paths.size() > max_files)
            paths.resize(max_files);
    }
    check(!paths.empty(), "No .az files found; supply an existing fixture directory or a file", 1);
    report(
        "Read-only I/O probe. OS cache stays enabled; reverse order does not create a cold cache.");
    report("Each pattern reuses one buffer; setup and allocation are outside the timed interval.");
    for (const auto &path : paths) {
        State initial = state(path);
        check(initial.size <= INT64_MAX, "File exceeds signed offset limit", 1);
        std::vector<std::pair<U, U>> sequential;
        for (U offset = 0; offset < initial.size; offset += BLOCK_SIZE)
            sequential.emplace_back(offset, std::min(BLOCK_SIZE, initial.size - offset));
        auto blocks = lower(name(path.extension())) == ".az" ? archive_ranges(path) : sequential;
        std::optional<B> reference;
        for (unsigned repeat = 0; repeat < repeats; ++repeat) {
            for (unsigned test = 0; test < 6; ++test) {
                unsigned selected = repeat % 2 ? 5 - test : test;
                unsigned backend = selected / 2;
                bool block_pattern = selected % 2;
                unchanged(path, initial);
                B digest = probe_case(path, block_pattern ? blocks : sequential, backend, repeat,
                                      block_pattern ? "archive_ranges" : "sequential_4MiB");
                if (!reference)
                    reference = digest;
                check(digest == *reference, "Read backends returned different contents");
            }
        }
        report("IO_PROBE_PASS ", name(path), " full_digest_match=true");
    }
    return 0;
}

#ifdef _WIN32
// Preserve Unicode Windows paths when dispatching the read-only probe.
int wmain(int argc, wchar_t **argv) {
    SetConsoleOutputCP(CP_UTF8);
#else
// Dispatch the portable read-only probe with bounded file and pass counts.
int main(int argc, char **argv) {
#endif
    std::signal(SIGINT, [](int) { g_interrupted = 1; });
    try {
        if (argc == 2 && Path(argv[1]) == "--help") {
            report("az_io_probe PATH [MAX_FILES=2] [REPEATS=2]; .az directory or individual file; "
                   "read-only");
            return 0;
        }
        check(argc >= 2 && argc <= 4, "Usage: az_io_probe PATH [MAX_FILES=2] [REPEATS=2]", 1);
        unsigned max_files = 2, repeats = 2;
        if (argc >= 3) {
            string value = name(Path(argv[2]));
            auto parsed = std::from_chars(value.data(), value.data() + value.size(), max_files);
            check(parsed.ec == std::errc{} && parsed.ptr == value.data() + value.size(),
                  "Invalid max files", 1);
        }
        if (argc >= 4) {
            string value = name(Path(argv[3]));
            auto parsed = std::from_chars(value.data(), value.data() + value.size(), repeats);
            check(parsed.ec == std::errc{} && parsed.ptr == value.data() + value.size(),
                  "Invalid repeats", 1);
        }
        check(max_files >= 1 && max_files <= 8 && repeats >= 1 && repeats <= 4,
              "Probe limits exceeded", 1);
        return run_probe(Path(argv[1]), max_files, repeats);
    } catch (const Failure &error) {
        std::cerr << error.what() << '\n';
        return error.code;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 7;
    }
}
