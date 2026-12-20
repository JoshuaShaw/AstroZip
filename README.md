# AstroZip 1.3.7 development preview

A C++20 astronomy archiver for FITS, SER, AVI, XISF and TIFF, with independent file concurrency and bounded parallel block decoding.

See README.zh-CN.md and docs/Release-1.3.7.md for build instructions, timing semantics, validation scope and migration notes.

Use CMake with vcpkg for production builds. Configure a Release build in VS Code and run CTest. The Windows helper is build_windows.ps1. The Linux LLVM-only fallback is test_build.sh.

--threads controls codec workers. --file-jobs controls concurrent files. --profile reports per-file service times; --progress controls periodic messages. Existing integrity and deletion behavior is retained. Archive format remains AZ 1.2.

Source conventions are recorded in .clang-format, .clang-tidy, .editorconfig and docs/Code-Style.md. One project-owned C++ class or struct per header. Standard tool-mandated configuration filenames and external API identifiers retain their required spellings.

This development version has been tested on Linux. Native Windows and macOS validation is still required.

Compression's mandatory Full verification now uses the codec pool. Immediate deletion supports concurrent files and publishes ready files without FIFO blocking. Decompression supports --writer=stream|native (default stream); decompression reader defaults to native-sequential. Use tools/benchmark_writers.ps1 to compare real decompression on isolated copies.

Default conversions now delete their sources only after the entire batch succeeds. Compression removes originals; decompression removes archives. Use --keep to retain them. All operations default to Quick checks for existing pairs; new outputs still require mandatory Full verification. Verification-only operations do not inherit conversion deletion. Diagnostic scripts explicitly retain their test fixtures.

Automatic file concurrency now uses byte-weighted input size. Block prefetch adapts to active files, with two bounded waves to keep workers supplied. Runtime-dispatched x86 CRC32C retains portable equivalence and the AZ 1.2 format. --profile reports pool/task occupancy and process CPU seconds/effective core usage. See docs/Hardware-Feed.zh-CN.md for benchmark limits and explicit overrides.
