#!/bin/sh
set -eu
# Test-only Linux fallback, GCC and LLVM 19. Use CMake for normal builds.
mkdir -p build
# Current executable name and its selected source path are script-owned loop state.
for g_target in astrozip az_vectors az_io_probe; do
    case "$g_target" in
        astrozip) g_source_file=src/main.cpp ;;
        az_io_probe) g_source_file=src/io_probe.cpp ;;
        az_vectors) g_source_file=tests/vectors.cpp ;;
    esac
    g++ -std=c++20 -DAZ_TEST_LLVM -Isrc -Wall -Wextra -O2 -pthread "$g_source_file" -o "build/$g_target" -lzstd -l:libcfitsio.so.10 -l:libLLVM.so.19.1 -lexpat
done
./build/az_vectors
python3 tests/test.py ./build/astrozip
python3 tests/edge.py ./build/astrozip

python3 tests/predictive.py ./build/astrozip

python3 tests/concurrency.py ./build/astrozip

python3 tests/cancellation.py ./build/astrozip

python3 tests/io_probe.py ./build/astrozip ./build/az_io_probe

python3 tests/native_reader.py ./build/astrozip

python3 tests/parallel_io.py ./build/astrozip

python3 tests/defaults.py ./build/astrozip

python3 tests/cleanup.py ./build/astrozip

python3 tests/hardware_feed.py ./build/astrozip

# GUI argument helpers are portable; the actual Win32 UI tests run in Windows CTest.
g++ -std=c++20 -Isrc/gui -Wall -Wextra -Wconversion -Werror -O2 tests/gui_vectors.cpp -o build/az_gui_vectors
./build/az_gui_vectors
if command -v pwsh >/dev/null 2>&1; then
    python3 tests/test_compare_directories.py "$(command -v pwsh)"
fi
