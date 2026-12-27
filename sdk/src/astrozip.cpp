#include "astrozip.h"
#include "core_includes.hpp"

// Isolate legacy header-defined types/functions when statically embedded in a host.
// All external/system headers have already been included at global scope.
namespace astrozip_sdk_core {
#include "structured_format_parsers.hpp"
#include "archive.hpp"
}
using namespace astrozip_sdk_core;

namespace {
std::mutex sdk_mutex;
static_assert(sizeof(astrozip_options) == 32);
static_assert(sizeof(astrozip_archive_info) == 40);
bool valid_utf8(const char *text);
struct ApiFailure : std::runtime_error {
    astrozip_status status;
    ApiFailure(astrozip_status s, const char *text) : std::runtime_error(text), status(s) {}
};
void require(bool good, astrozip_status status, const char *text) {
    if (!good) throw ApiFailure(status, text);
}
void error_text(char *buffer, size_t size, const char *text) noexcept {
    if (!buffer || !size) return;
    if (!valid_utf8(text)) text = "Operation failed; filesystem diagnostic was not UTF-8";
    size_t n = std::min(size - 1, std::strlen(text));
    // Do not truncate a UTF-8 message in the middle of a code point.
    while (n && (static_cast<unsigned char>(text[n]) & 0xc0) == 0x80) --n;
    std::memcpy(buffer, text, n);
    buffer[n] = 0;
}
bool valid_utf8(const char *text) {
    const auto *p = reinterpret_cast<const unsigned char *>(text);
    while (*p) {
        uint32_t c = *p++;
        if (c < 0x80) continue;
        unsigned count;
        uint32_t minimum;
        if (c >= 0xc2 && c <= 0xdf) { count = 1; minimum = 0x80; c &= 0x1f; }
        else if (c >= 0xe0 && c <= 0xef) { count = 2; minimum = 0x800; c &= 0xf; }
        else if (c >= 0xf0 && c <= 0xf4) { count = 3; minimum = 0x10000; c &= 7; }
        else return false;
        while (count--) {
            if ((*p & 0xc0) != 0x80) return false;
            c = (c << 6) | (*p++ & 0x3f);
        }
        if (c < minimum || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff)) return false;
    }
    return true;
}
Path path_from(const char *text) {
    require(text && *text && valid_utf8(text), ASTROZIP_INVALID_ARGUMENT, "Path must be nonempty UTF-8");
    return fs::absolute(fs::path(std::u8string(text, text + std::strlen(text)))).lexically_normal();
}
State input_state(const Path &path) {
    std::error_code ec;
    const auto status = fs::symlink_status(path, ec);
    require(!ec || ec == std::errc::no_such_file_or_directory, ASTROZIP_IO_ERROR, "Cannot inspect input");
    require(status.type() != fs::file_type::not_found, ASTROZIP_INPUT_MISSING, "Input does not exist");
    require(fs::is_regular_file(status), ASTROZIP_INVALID_ARGUMENT, "Input must be a regular file, not a link");
    return state(path); // also rejects Windows reparse points
}
void output_available(const Path &path) {
    std::error_code ec;
    const auto status = fs::symlink_status(path, ec);
    require(!ec || ec == std::errc::no_such_file_or_directory, ASTROZIP_IO_ERROR, "Cannot inspect output");
    require(status.type() == fs::file_type::not_found, ASTROZIP_OUTPUT_EXISTS, "Output already exists");
    require(fs::is_directory(path.parent_path()), ASTROZIP_INVALID_ARGUMENT, "Output directory does not exist");
}
astrozip_options options_from(const astrozip_options *options) {
    astrozip_options result{};
    astrozip_options_init(&result);
    if (options) {
        require(options->struct_size >= sizeof(result), ASTROZIP_INVALID_ARGUMENT, "Options structure is too small");
        result = *options;
    }
    require(result.threads <= 64, ASTROZIP_INVALID_ARGUMENT, "Thread count must be 0..64");
    for (auto value : result.reserved)
        require(value == 0, ASTROZIP_INVALID_ARGUMENT, "Reserved options must be zero");
    if (!result.threads) result.threads = std::max(1u, std::min(8u, std::thread::hardware_concurrency()));
    if (!result.memory_budget_bytes) result.memory_budget_bytes = 256 * MEBIBYTE;
    require(result.memory_budget_bytes >= 64 * MEBIBYTE, ASTROZIP_INVALID_ARGUMENT, "Scheduling budget must be at least 64 MiB");
    return result;
}
template<class F> astrozip_status boundary(char *error, size_t size, F operation) noexcept {
    if (!error && size) return ASTROZIP_INVALID_ARGUMENT;
    error_text(error, size, "");
    try {
        std::lock_guard lock(sdk_mutex);
        operation();
        return ASTROZIP_OK;
    } catch (const ApiFailure &failure) {
        error_text(error, size, failure.what()); return failure.status;
    } catch (const Failure &failure) {
        error_text(error, size, failure.what());
        if (failure.code == 6) return ASTROZIP_INTEGRITY_ERROR;
        if (failure.code == 1 || failure.code == 3) return ASTROZIP_UNSUPPORTED_FORMAT;
        return ASTROZIP_IO_ERROR;
    } catch (const std::bad_alloc &) {
        error_text(error, size, "Out of memory"); return ASTROZIP_OUT_OF_MEMORY;
    } catch (const std::filesystem::filesystem_error &failure) {
        error_text(error, size, failure.what()); return ASTROZIP_IO_ERROR;
    } catch (const std::exception &failure) {
        error_text(error, size, failure.what()); return ASTROZIP_INTERNAL_ERROR;
    } catch (...) {
        error_text(error, size, "Unknown SDK error"); return ASTROZIP_INTERNAL_ERROR;
    }
}
}

uint32_t astrozip_sdk_abi_version(void) noexcept { return ASTROZIP_SDK_ABI_VERSION; }
const char *astrozip_sdk_version(void) noexcept { return "1.4.0-dev; SDK ABI 1; AZ 1.2"; }
void astrozip_options_init(astrozip_options *options) noexcept {
    if (options) { *options = {}; options->struct_size = sizeof(*options); }
}
astrozip_status astrozip_compress_file(const char *input, const char *output,
    const astrozip_options *options, char *error, size_t size) noexcept {
    return boundary(error, size, [&] {
        const auto config = options_from(options);
        const auto source = path_from(input), destination = path_from(output);
        const auto before = input_state(source);
        output_available(destination);
        require(family(source) != 0, ASTROZIP_UNSUPPORTED_FORMAT, "Unsupported source file extension");
        const auto plan = classify(source);
        unchanged(source, before);
        Pool pool(config.threads, config.memory_budget_bytes);
        Temp temporary(destination);
        pack(source, temporary, plan, before, pool, config.threads);
        verify(temporary.p, 2, source, nullptr, &pool, config.threads);
        unchanged(source, before);
        temporary.commit(destination);
    });
}
astrozip_status astrozip_decompress_file(const char *input, const char *output,
    const astrozip_options *options, char *error, size_t size) noexcept {
    return boundary(error, size, [&] {
        const auto config = options_from(options);
        const auto source = path_from(input), destination = path_from(output);
        const auto before = input_state(source);
        output_available(destination);
        Pool pool(config.threads, config.memory_budget_bytes);
        Temp temporary(destination);
        unpack(source, temporary, pool, config.threads);
        unchanged(source, before);
        temporary.commit(destination);
    });
}
astrozip_status astrozip_verify_file(const char *input, const char *original,
    const astrozip_options *options, char *error, size_t size) noexcept {
    return boundary(error, size, [&] {
        const auto config = options_from(options);
        const auto source = path_from(input);
        const auto before = input_state(source);
        Path partner;
        State partner_before{};
        if (original) { partner = path_from(original); partner_before = input_state(partner); }
        Pool pool(config.threads, config.memory_budget_bytes);
        verify(source, 2, partner, nullptr, &pool, config.threads);
        unchanged(source, before);
        if (original) unchanged(partner, partner_before);
    });
}
astrozip_status astrozip_get_archive_info(const char *input, astrozip_archive_info *info,
    char *error, size_t size) noexcept {
    return boundary(error, size, [&] {
        require(info && info->struct_size >= sizeof(*info), ASTROZIP_INVALID_ARGUMENT, "Info structure is missing or too small");
        const auto source = path_from(input);
        const auto before = input_state(source);
        Reader reader(source);
        const auto meta = inspect(reader);
        astrozip_archive_info result{};
        result.struct_size = sizeof(result);
        result.archive_major = uint32_t(read_int(meta.header, 8, 2));
        result.archive_minor = uint32_t(read_int(meta.header, 10, 2));
        result.file_family = uint32_t(meta.type);
        result.original_size = meta.size;
        result.archive_size = reader.length;
        result.full_verified_flag = meta.footer[4] != 0;
        unchanged(source, before);
        *info = result;
    });
}
