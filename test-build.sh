#!/bin/sh
set -eu
# Test-only Linux fallback, GCC and LLVM 19. Use CMake for normal builds.
mkdir -p build
for target in astrozip az_vectors; do
    case "$target" in
        astrozip) file=src/main.cpp ;;
        az_vectors) file=tests/vectors.cpp ;;
    esac
    g++ -std=c++20 -DAZ_TEST_LLVM -Isrc -Wall -Wextra -O2 -pthread "$file" -o "build/$target" -lzstd -l:libcfitsio.so.10 -l:libLLVM.so.19.1 -lexpat
done
./build/az_vectors
python3 tests/test.py ./build/astrozip
python3 tests/edge.py ./build/astrozip

python3 tests/predictive.py ./build/astrozip
