# AstroZip

Lossless, byte-preserving compression for astronomical images and recordings.

**Software:** 1.4.0-dev · **Archive format:** AZ 1.2 · **Language:** C++20

[中文说明](README.zh-CN.md) · [Developer SDK](sdk/README.md) · [License](LICENSE) · [Third-party notices](THIRD_PARTY_NOTICES.md)

The **Windows / macOS / Linux GUI now shares one Qt Widgets implementation**.
See [README-Desktop.md](README-Desktop.md) for developer setup, runtime packaging
and platform differences. Windows keeps the six Explorer actions; Finder menu
integration is a later step. Windows and macOS downloads include the required Qt runtime; Linux uses system Qt.

AstroZip recursively scans a directory and creates one `.az` archive per supported
file. It restores the original file bytes, rather than exporting or re-encoding an
image. Supported file families are **FITS, SER, AVI, XISF and TIFF**. Compression
selection depends on the detected content; supported content that is already
compressed can be stored without another compression pass. Files outside the
supported set are skipped during directory compression.

> **Source deletion is enabled by default.** Compression deletes original files;
> decompression deletes `.az` archives. Deletion is deferred until the conversion
> batch succeeds. Add **`--keep`** to retain sources. The examples below use
> `--keep` so that a first trial preserves the inputs.

Preview 4 adds 13 interface languages, a compact bottom control row and a language
selector with remembered preferences. See the [language guide](docs/GUI-Languages.zh-CN.md).
Engine logs, shell-menu entries and installer output retain their existing language.

## Downloads — 1.4.0 Preview 4

Get the tested GUI **and** CLI from [GitHub Releases](https://github.com/JoshuaShaw/AstroZip/releases):

| Platform | Download | Start |
| --- | --- | --- |
| Windows x64 | windows-x64.zip | astrozip_gui.exe / astrozip.exe |
| macOS Apple Silicon | macos-arm64.zip | AstroZip.app; bundled CLI astrozip-cli |
| Ubuntu 24.04 x64 | linux-x64.tar.gz | bin/astrozip_gui / bin/astrozip |

Windows/Mac include Qt; Linux needs system Qt 6. No compilation is needed for
these downloads. There is no Intel Mac or ARM Linux binary yet. See the
[desktop guide](README-Desktop.md), [Linux quick start](README-Linux.md), or
[中文下载说明](docs/Download.zh-CN.md). Mac is not Developer ID signed/notarized;
Linux is not a universal bundle. Releases remain previews. Source deletion is
on by default; uncheck it in the GUI or use `--keep` in the CLI.

## Developer SDK — 1.0 preview

Add `.az` support to another application with the **AstroZip Codec SDK**.
The C-compatible API wraps the existing C++ engine, requires no Qt and does not
launch the CLI. Build from source or use a prebuilt shared library:

- [SDK 1.0.0 preview downloads — Windows x64, Linux x64 and macOS Apple Silicon](https://github.com/JoshuaShaw/AstroZip/releases/tag/sdk-v1.0.0)
- [SDK guide, API contract and C/Python examples](sdk/README.md)
- [Public C header](sdk/include/astrozip.h) · [中文接入说明](docs/SDK.zh-CN.md)

The SDK provides file compression, decompression, Full verification and archive
metadata inspection. **SDK inputs are always retained and existing outputs are
never overwritten**; its policy differs from the desktop/CLI conversion default.
The first SDK exposes file-level operations, not streaming or random access.
SDK source is MIT licensed; dependencies retain their own licenses. ABI 1 and
SDK versions are independent of the desktop version and AZ 1.2 archive format.

For an installed SDK, point `CMAKE_PREFIX_PATH` to its extracted root:

```cmake
find_package(AstroZipCodec 1 CONFIG REQUIRED)
target_link_libraries(your_app PRIVATE AstroZip::Codec)
```

For source integration use the complete project tree; the SDK guide documents
`add_subdirectory`, dependencies and runtime deployment. SDK downloads are
separate from the ordinary GUI/CLI application packages.

## Windows interface

**Downloaded the Windows ZIP? Start with the [Windows installation and quick-start guide](README-Windows.md)** ([中文](README-Windows.zh-CN.md)). It covers menu installation/removal, the six right-click actions, moving/updating the app and default source deletion.

Windows builds now include **astrozip_gui.exe** beside **astrozip.exe**. Select or
drag one file/directory into the window, choose compression or decompression and
press **Start**. Directories are recursive. The GUI uses the same codec and
verification engine as the command line. Source deletion is checked by default;
uncheck it to retain inputs. The GUI asks before starting a deletion-enabled run.

**Install right-click menus** installs a signed per-user identity package and
Explorer extension. Windows 11 shows an AstroZip flyout in its main menu with
six actions: open compression/decompression settings, open and start either
conversion immediately, or open verified cleanup settings for archives or originals.
Both cleanup entries wait for Start and require deletion confirmation. Local development installation creates a per-user signing
certificate; see the guide before installing. The GUI closes for package registration.
See the [Windows GUI guide](docs/Windows-GUI.md)
for build, cancellation, logging and limitations.


## Build from source

### Requirements

- A C++20 compiler. On Windows, use Visual Studio or Build Tools with the
  **Desktop development with C++** workload and a Windows SDK.
- CMake 3.21.1 or newer. Your CMake version must also support your chosen compiler
  and generator; newer Visual Studio releases may require a newer CMake.
- Git and vcpkg. GUI builds additionally require a shared Qt 6 SDK (Widgets and Test);
  downloaded release users do not install Qt. See README-Desktop.md.
- Python 3 to run the Python-based tests. PowerShell 7 (`pwsh`) enables the
  directory-comparison test and the supplied Windows diagnostic scripts.

CMake resolves BLAKE3, Zstandard, CFITSIO, zlib and Expat through the tracked
`vcpkg.json` manifest. Keep its dependency baseline when reproducing a build.
The first configuration needs network access to acquire/build dependencies.
Conda and a GPU are not required.

### Windows (x64)

Open a Visual Studio Developer PowerShell with the x64 build environment, or a
VS Code terminal configured to load that environment.

Clone AstroZip and enter its directory:

```powershell
git clone https://github.com/JoshuaShaw/AstroZip.git
Set-Location AstroZip
```

If you already have a working vcpkg installation, point `VCPKG_ROOT` to it. For
example, using a standalone installation at `C:\dev\vcpkg`:

```powershell
$env:VCPKG_ROOT = 'C:\dev\vcpkg'
```

If you do not have vcpkg, first create that parent directory and install it:

```powershell
New-Item -ItemType Directory -Path 'C:\dev' -Force | Out-Null
git clone https://github.com/microsoft/vcpkg.git C:\dev\vcpkg
& 'C:\dev\vcpkg\bootstrap-vcpkg.bat'
$env:VCPKG_ROOT = 'C:\dev\vcpkg'
```

For the shared GUI, first run `tools/setup_qt_windows.ps1`, then
`tools/build_qt_windows.ps1` as described in README-Desktop.md.
For a CLI-only build without Qt, configure and test as follows:

```powershell
cmake -S . -B build -A x64 `
    "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" `
    -DVCPKG_TARGET_TRIPLET=x64-windows-static `
    -DBUILD_TESTING=ON -DBUILD_QT_GUI=OFF -DBUILD_WINDOWS_GUI=OFF

cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\build\Release\astrozip.exe --version
```

Run each step after the previous one succeeds. The executable is
`build\Release\astrozip.exe`. With Python and PowerShell 7 discovered at configure
time, the test count depends on the enabled frontend and tools.

The legacy `build_windows.ps1` helper now forwards to the shared Qt build helper:

```powershell
.\build_windows.ps1 -VcpkgRoot $env:VCPKG_ROOT
```

If a downloaded script is blocked by the local execution policy, invoke that
trusted project script in a separate PowerShell process:

```powershell
pwsh -NoProfile -ExecutionPolicy Bypass `
    -File .\build_windows.ps1 -VcpkgRoot $env:VCPKG_ROOT
```

In VS Code, install Microsoft's **CMake Tools** extension, configure the vcpkg
toolchain and x64 target, run **CMake: Configure**, select the **Release** build
variant, and run **CMake: Build** (normally **F7**). An ordinary terminal profile
does not by itself configure the CMake extension's build environment.

### Linux and macOS

GitHub Actions builds and tests Linux x64 and macOS ARM64, including the shared
GUI and CLI. Other architectures and OS versions need validation. Install
CMake, Git, Python 3, Ninja and a C++20 compiler; on macOS install the Xcode Command
Line Tools. vcpkg ports may need additional platform build tools.

For a standalone vcpkg installation:

```sh
git clone https://github.com/microsoft/vcpkg.git ../vcpkg
../vcpkg/bootstrap-vcpkg.sh
export VCPKG_ROOT="$(cd ../vcpkg && pwd)"
```

From the AstroZip source directory, configure a separate build tree:

```sh
cmake -S . -B build -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DBUILD_QT_GUI=OFF \
    -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
    -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/astrozip --version
```

Use a vcpkg target triplet appropriate to your host if automatic detection is not
suitable. Do not reuse a Windows build tree on another platform.
`test_build.sh` is a Linux/LLVM-specific local test fallback, not the normal
installation path and not a portable substitute for this CMake build.

## Quick start

Paths may name a single file or a directory. Directory processing is recursive.
Quote paths containing spaces.

Compress while retaining originals:

```powershell
.\build\Release\astrozip.exe "D:\AstroData" -c --keep
```

Decompress while retaining archives:

```powershell
.\build\Release\astrozip.exe "D:\AstroData" -d --keep
```

For example, `capture.ser` becomes `capture.ser.az`; decompression restores the
corresponding original file. If a target already exists, AstroZip treats it as a
pair to check instead of silently overwriting it. It may ask for confirmation.
A mismatch or other validation failure is reported.

Preview a compression plan without changing files:

```powershell
.\build\Release\astrozip.exe "D:\AstroData" -c --dry-run
```

A dry run still scans/parses inputs and may perform checks; it is not necessarily
an instant directory listing.

To use the default deferred source deletion deliberately:

```powershell
.\build\Release\astrozip.exe "D:\AstroData" -c --delete=deferred
.\build\Release\astrozip.exe "D:\AstroData" -d --delete=deferred
```

Use the executable path `./build/astrozip` and your native data path on Linux or
macOS. The CLI options are the same.

## Checks and deletion

The `--check` selection controls verification operations and existing pairs. It
**does not disable mandatory verification of newly produced outputs**.

| Level | Behavior |
| --- | --- |
| `--check=quick` (default) | Structural checks and sampled digests; existing-pair differences outside the sampled regions can be missed. |
| `--check=normal` | Reads the archive and checks its full digest and stored block integrity without decoding the payload; with a paired original, also checks its full digest. |
| `--check=full` | Decodes all payload data and verifies the full restored digest; when an original is supplied as a pair, compares the decoded bytes with it. |

A new archive undergoes mandatory Full verification. A newly restored file is
synchronized/closed and fully read back for digest verification before it is
published. Archives lacking the completed Full-verification flag can require
Full verification even when a lower check level was requested.

`--keep` retains conversion sources. `--delete=deferred` is the conversion default;
`--delete=immediate` removes each source after that file's output has been verified
and published. Immediate deletion can still process multiple files concurrently.
`--keep` and `--delete` cannot be combined. Quick checks can prompt for confirmation
before deleting an existing paired file based on sampled evidence.

Verify archives without requesting source deletion:

```powershell
.\build\Release\astrozip.exe "D:\AstroData" --verify --check=full
```

The explicit cleanup operations are `--clean=original` and `--clean=compressed`.
They remove the selected side of verified pairs and skip unpaired files. Use
`--dry-run` to inspect a cleanup plan before executing it.

## Performance and diagnostics

AstroZip automatically chooses codec workers and initial file concurrency using
available CPU resources, a working-memory budget and scanned file sizes. There is
no machine-model-specific tuning requirement and no continuous CPU-load autotuner.
For example, with enough files/memory, 32 workers typically select four concurrent
files for roughly 32 MiB FITS, and two for large SER files.

| Option | Purpose/default |
| --- | --- |
| `--threads=N` | Codec worker limit; automatic if omitted and constrained by the memory budget. |
| `--file-jobs=N` | Explicit concurrent-file limit; otherwise selected automatically after scanning. |
| `--memory=4G` | Working-budget override; integer `M`/`G` or `MiB`/`GiB` units. This is not a hard process-RSS limit. |
| `--profile` | Enables per-stage, thread-pool and process-CPU diagnostics; off by default. |
| `--progress=SECONDS` | Progress interval, default 5 seconds; `0` disables periodic progress. |
| `--reader=native-sequential` | Default decompression archive/readback backend; alternatives `stream` and `native`. |
| `--writer=stream` | Default decompression output backend; alternative `native`. |
| `--crc=auto` | Uses x86/x64 CRC32C hardware instructions when supported, with portable fallback. `portable` allows comparison. |
| `--log=NEWFILE` | Writes a log to a new file; cannot be combined with `--dry-run`. |

`--reader` and `--writer` are currently decompression-only options.
A retaining diagnostic run might use:

```powershell
.\build\Release\astrozip.exe "D:\AstroData" -c --keep `
    --threads=32 --file-jobs=4 --profile --log="D:\astrozip-compress.log"
```

The final speed uses original/restored byte volume divided by elapsed time.
Concurrent per-stage service times can overlap and must not be added as though
they were sequential wall time. Thread-pool occupancy is not OS CPU utilization;
`PROFILE_CPU` reports process CPU time and mean equivalent core usage. File sizes,
content, storage and cache state affect results; higher CPU utilization alone is
not a compression-throughput measurement.

Diagnostic helpers in `tools/` include `benchmark_hardware.ps1`,
`benchmark_file_jobs.ps1`, `benchmark_readers.ps1`, `benchmark_writers.ps1` and
`compare_directories.ps1`. Check each script's parameters before running it.

## Status, compatibility and contributing

This is a **development preview**. Linux regression testing and maintainer-run
Windows builds/round-trip comparisons have been performed, but this is not a
claim of complete validation across Windows, Linux and macOS or every file type.
Run the tests on your build and try retained copies before adopting a new version.
Non-ASCII filenames can produce an encoding warning; this release does not
provide automatic cross-platform filename-encoding conversion.

The archive format remains **AZ 1.2**; the software release number is separate.
The format documentation is currently split across the
[base AZ specification](docs/AstroZip-V1.0-AZ-Format-Review02.md),
[rANS extension](docs/RANS-1.1.md) and
[predictive extension](docs/Predictive-1.2.md).
The base document contains historical draft wording; it is not by itself a
complete, consolidated AZ 1.2 implementation guide.
The [1.4.0 release notes](docs/Release-1.4.0.md) describe the Windows GUI.
The [1.3.7 release notes](docs/Release-1.3.7.md) describe earlier scheduling
and CRC changes. Some detailed historical/diagnostic documents are in Chinese;
the build and usage instructions on this page are self-contained in English.

Report reproducible issues at [GitHub Issues](https://github.com/JoshuaShaw/AstroZip/issues).
Include the AstroZip version, OS/compiler, command, relevant log and a minimal
shareable sample when possible. Coding conventions are in
[docs/Code-Style.md](docs/Code-Style.md).

## License

AstroZip-maintained code is available under the [MIT license](LICENSE), subject to
existing third-party rights. Preserve the
[third-party notices](THIRD_PARTY_NOTICES.md) and included license texts, including
the Bitshuffle acknowledgement. External dependencies retain their own licenses;
source publication does not replace the notices required when distributing a
linked executable.
