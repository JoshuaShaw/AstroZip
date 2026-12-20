# AstroZip 1.3.1-dev

Fix the C4244 warnings caused by passing 64-bit byte counts to a floating-point size formatter. Capacity formatting now uses integer arithmetic, including rounding to two significant digits. Throughput uses a separate formatter with an intentional, documented display-only conversion. No warnings are disabled.

The AZ format and integrity policies are unchanged. Linux regression tests passed: vectors, integration (24 CLI invocations), corruption/deletion guards, predictive FITS, independent file jobs, profiling, deferred deletion and SIGINT cleanup. An additional 3068-case decimal-reference check covered rounding boundaries and UINT64_MAX. Native MSVC verification remains required.

Upgrade: extract into the existing project directory, allow replacement, configure CMake again, build Release and run ctest --test-dir build -C Release --output-on-failure. The upgrade package omits vcpkg.json and .vscode settings to preserve local configuration.
