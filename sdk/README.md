# AstroZip Codec SDK — C ABI 1 / SDK 1.0.0

Embed the existing AZ engine without launching a command-line process or linking
Qt. The implementation is C++20; the public `astrozip.h` header is C-compatible.
AstroZip source and this SDK are MIT licensed. Compression/parser dependencies
retain their own licenses, included in binary SDK downloads.

## Contract

- Synchronous file compression, decompression, Full verification and structural
  metadata inspection. Supports the same FITS/SER/AVI/XISF/TIFF input families.
- Compression classifies by the input filename extension and validates content;
  temporary input files must keep the appropriate .fits/.ser/etc. extension.
- **Never deletes input files. Never overwrites an existing destination.** Pass an
  explicit output path; the SDK never chooses an archived filename as a destination.
- AZ 1.2 is unchanged. The CLI reads SDK archives and the SDK reads CLI archives.
- Newly created archives undergo Full verification and comparison to the input;
  restored output is synchronized and read back before publication.
- Inputs and directories must remain stable during calls. Links/reparse input
  files are rejected. This is a library, not a filesystem sandbox.
- Error returns and caller-owned UTF-8 error buffers; C++ exceptions do not cross
  the C boundary. Initialize options with `astrozip_options_init`. Pass NULL for
  defaults. Options have a size and reserved fields for ABI evolution.
- All paths are UTF-8 on every platform. The C example converts Windows wide
  command-line arguments to UTF-8 before calling the API.
- Calls through one SDK instance are serialized for the current shared engine
  state. Each call still uses internal worker threads. SDK calls do not install
  signal handlers or alter the host's SIGINT handler. ABI 1 has no progress or
  cancellation callbacks; run long operations off your GUI thread and let them
  finish. Do not terminate the worker thread or unload an active library.
- Automatic threads are capped at 8; explicit 1..64. The default 256 MiB memory
  setting is a scheduling budget, not a strict process-memory cap.
- A filesystem error after atomic publication can leave a verified destination
  despite an error return. Inspect it; do not blindly delete or retry with overwrite.
- `get_archive_info` is structural inspection, not Full verification. Its recorded
  full-verified flag must never be treated as proof of present-day integrity.

This first SDK does not expose random reads, stream callbacks, in-memory image
encoding, FITS internal codecs or XISF internal codecs. To open an `.az` image,
decompress to an application-managed temporary file and pass that to your normal
FITS/SER/etc. reader. The SDK does not delete that temporary output for you.

## Use source in another application

Use the **complete AstroZip source tree**, including `sdk/`, `src/`, `vcpkg.json`
and license files. This is not a standalone single C implementation. Configure
the parent project with a C++20 compiler and the same established dependencies
(BLAKE3, Zstandard, CFITSIO, zlib, Expat, Threads), for example through vcpkg.
The host's dependency manifest must supply them; a nested repository does not
replace the parent's manifest automatically. Internal engine types are isolated in
a private SDK namespace so common host types such as Reader or Pool do not collide.

```cmake
cmake_minimum_required(VERSION 3.21.1)
project(MyApplication LANGUAGES C CXX)
set(ASTROZIP_BUILD_APPS OFF CACHE BOOL "" FORCE)
set(ASTROZIP_SDK_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory(external/AstroZip)
add_executable(myapp main.c)
target_link_libraries(myapp PRIVATE AstroZip::Codec)
# For a shared Windows build, copy $<TARGET_FILE:AstroZip::Codec> beside myapp.
```

The default SDK is shared, giving a C ABI boundary without exposing C++ runtime
objects. `-DASTROZIP_SDK_SHARED=OFF` builds a static library for source integration;
all linked dependencies and the host must then use compatible compiler/runtime,
architecture and PIC settings. For Windows x64-windows-static, static consumers
must match `/MT`. Shared SDK users can use a different host CRT because no CRT
allocated objects cross the API. Do not mix incompatible prebuilt C++ dependencies.

## Build and install only the SDK

No Qt is required. From the project root, for example:

```sh
cmake -S . -B build-sdk -DCMAKE_BUILD_TYPE=Release \
  -DASTROZIP_BUILD_APPS=OFF -DASTROZIP_BUILD_SDK=ON \
  -DCMAKE_TOOLCHAIN_FILE=/path/to/vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build build-sdk --config Release --parallel 2
cmake --install build-sdk --config Release --prefix sdk-install --component AstroZipSDK
```

On Windows select x64 and `-DVCPKG_TARGET_TRIPLET=x64-windows-static` with the
Visual Studio generator. Always specify `--component AstroZipSDK` for SDK
installation. Ordinary application installs exclude this component, preserving
the existing desktop download layout.

## Use an installed or prebuilt SDK

Pass the extracted SDK root as CMAKE_PREFIX_PATH. A C-only host does not need Qt,
a C++ compiler, vcpkg or the private codec headers for a shared SDK:

```cmake
project(MyApplication LANGUAGES C)
find_package(AstroZipCodec 1 CONFIG REQUIRED)
add_executable(myapp main.c)
target_link_libraries(myapp PRIVATE AstroZip::Codec)
```

On Windows keep `bin/astrozip_codec.dll` beside the host executable; the `.lib` is
its import library. Linux/macOS developers must package the shared library and
set the application's loader paths appropriately. The SDK CMake target supports
relocation, but is not a complete installer for the host app. Mac applications
should sign their embedded library with the rest of their application.
Binary builds match the architecture and system runtime of their runner; a Linux
x64 SDK built on Ubuntu 24.04 is not a universal binary for older distributions.

## Minimal C call

```c
#include <astrozip.h>
#include <stdio.h>
int save_archive(void) {
    astrozip_options options;
    char error[1024];
    astrozip_options_init(&options);
    options.threads = 2;
    astrozip_status result = astrozip_compress_file(
        "capture.fits", "capture.fits.az", &options, error, sizeof error);
    if (result != ASTROZIP_OK) fprintf(stderr, "%s\n", error);
    return result;
}
```

`astrozip_decompress_file` has the same argument shape. `astrozip_verify_file`
optionally accepts an original file for byte comparison. For inspection initialize
`astrozip_archive_info info = {0}; info.struct_size = sizeof info;` and call
`astrozip_get_archive_info`. Never make deletion decisions from metadata alone.

Complete examples: `examples/file.c`, `examples/python.py`, and
`examples/consumer/CMakeLists.txt`. They use caller-owned buffers and do not ask
interactive questions or delete any inputs. C# hosts can use the same exported C
functions through P/Invoke with cdecl and explicitly UTF-8 encoded paths.

## Binary SDK artifacts and validation

Normal CI builds the SDK and real C client on Windows, Linux and macOS. Tests cover
Unicode paths, retained inputs, no-overwrite behavior, malformed options, corrupt
archives, Full pair comparison, concurrent callers, CLI interoperability and an
independent installed pure C consumer. Shared exports are limited to `astrozip_*`.

The workflow uploads **separate SDK artifacts**, `AstroZip-SDK-<triplet>`, containing
a versioned ZIP (Windows) or tar.gz (Linux/macOS), checksums, public header, library,
CMake package, examples and license notices. SDK artifacts are not silently added
to the desktop Release; the four existing application/source attachment checks
remain unchanged. Publish SDK assets separately after reviewing a successful run.

ABI version 1 is independent of the engine's development label and AZ archive
format version. Future compatible versions must preserve function signatures and
existing field layout; new capabilities use new functions or versioned options.
