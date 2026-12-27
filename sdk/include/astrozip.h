#ifndef ASTROZIP_SDK_H
#define ASTROZIP_SDK_H
#include <stddef.h>
#include <stdint.h>
#if defined(_WIN32) && !defined(ASTROZIP_SDK_STATIC)
# if defined(ASTROZIP_SDK_BUILD)
#  define ASTROZIP_API __declspec(dllexport)
# else
#  define ASTROZIP_API __declspec(dllimport)
# endif
#elif defined(__GNUC__)
# define ASTROZIP_API __attribute__((visibility("default")))
#else
# define ASTROZIP_API
#endif
#ifdef __cplusplus
extern "C" {
#define ASTROZIP_NOEXCEPT noexcept
#else
#define ASTROZIP_NOEXCEPT
#endif
#define ASTROZIP_SDK_ABI_VERSION 1u

typedef enum astrozip_status {
    ASTROZIP_OK = 0,
    ASTROZIP_INVALID_ARGUMENT = 1,
    ASTROZIP_INPUT_MISSING = 2,
    ASTROZIP_OUTPUT_EXISTS = 3,
    ASTROZIP_UNSUPPORTED_FORMAT = 4,
    ASTROZIP_IO_ERROR = 5,
    ASTROZIP_INTEGRITY_ERROR = 6,
    ASTROZIP_OUT_OF_MEMORY = 7,
    ASTROZIP_INTERNAL_ERROR = 8
} astrozip_status;

typedef struct astrozip_options {
    uint32_t struct_size;
    uint32_t threads;               /* 0: automatic, capped at 8; explicit 1..64 */
    uint64_t memory_budget_bytes;   /* 0: 256 MiB scheduling budget, not a hard memory limit */
    uint32_t reserved[4];           /* must be zero */
} astrozip_options;

typedef struct astrozip_archive_info {
    uint32_t struct_size;           /* initialize to sizeof(astrozip_archive_info) */
    uint32_t archive_major;
    uint32_t archive_minor;
    uint32_t file_family;           /* 1 FITS, 2 SER, 3 AVI, 4 XISF, 5 TIFF */
    uint64_t original_size;
    uint64_t archive_size;
    uint32_t full_verified_flag;    /* recorded flag, NOT proof that current bytes are intact */
    uint32_t reserved;
} astrozip_archive_info;

ASTROZIP_API uint32_t astrozip_sdk_abi_version(void) ASTROZIP_NOEXCEPT;
ASTROZIP_API const char *astrozip_sdk_version(void) ASTROZIP_NOEXCEPT;
ASTROZIP_API void astrozip_options_init(astrozip_options *options) ASTROZIP_NOEXCEPT;
/* All paths/messages are UTF-8. Calls are synchronous, contain all C++ exceptions,
   never delete inputs, never overwrite outputs and do not install signal handlers.
   options may be NULL. error may be NULL iff error_capacity is 0.
   Error buffers are caller-owned, NUL terminated when capacity > 0, possibly truncated.
   On failure a destination may exist ONLY if publication succeeded before a later
   filesystem durability/identity check failed. Never delete such a file blindly.
   Calls through one loaded SDK are serialized; individual calls use worker threads.
   Caller must keep inputs and directories stable during a call. */
ASTROZIP_API astrozip_status astrozip_compress_file(const char *input_utf8, const char *output_utf8,
    const astrozip_options *options, char *error, size_t error_capacity) ASTROZIP_NOEXCEPT;
ASTROZIP_API astrozip_status astrozip_decompress_file(const char *input_utf8, const char *output_utf8,
    const astrozip_options *options, char *error, size_t error_capacity) ASTROZIP_NOEXCEPT;
/* original_utf8 may be NULL: full archive decoding/digest verification only.
   With a partner supplied, decoded bytes are also compared to that original. */
ASTROZIP_API astrozip_status astrozip_verify_file(const char *archive_utf8, const char *original_utf8,
    const astrozip_options *options, char *error, size_t error_capacity) ASTROZIP_NOEXCEPT;
/* Structural metadata inspection only. Use verify_file for full integrity checking.
   info is valid only on success; no archived filename is used as an output path. */
ASTROZIP_API astrozip_status astrozip_get_archive_info(const char *archive_utf8,
    astrozip_archive_info *info, char *error, size_t error_capacity) ASTROZIP_NOEXCEPT;
#ifdef __cplusplus
}
#endif
#endif
