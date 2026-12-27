#pragma once

#include <algorithm>
#include <atomic>
#include <tuple>
#include <cerrno>
#include <array>
#include <bit>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <csignal>
#include <deque>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <map>
#include <set>
#include <span>
#include <vector>
#include <thread>
#include <random>
#include <optional>
#include <sstream>
#include <iomanip>
#include <condition_variable>
#include <functional>
#include <cmath>
#include <cstdio>
#include <zstd.h>
#include <expat.h>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#ifdef __linux__
#include <sched.h>
#else
#include <sys/sysctl.h>
#endif
#endif
#ifdef AZ_TEST_LLVM
// Test-only adapter for the system LLVM BLAKE3 C ABI.
#include "blake3_hasher.hpp"
#define blake3_hasher_init llvm_blake3_hasher_init
#define blake3_hasher_update llvm_blake3_hasher_update
#define blake3_hasher_finalize llvm_blake3_hasher_finalize
extern "C" {
void blake3_hasher_init(blake3_hasher *);
void blake3_hasher_update(blake3_hasher *, const void *, size_t);
void blake3_hasher_finalize(const blake3_hasher *, uint8_t *, size_t);
}
#else
#include <blake3.h>
#endif
extern "C" {
int fits_rcomp(int *, int, unsigned char *, int, int);
int fits_rcomp_short(short *, int, unsigned char *, int, int);
int fits_rcomp_byte(signed char *, int, unsigned char *, int, int);
int fits_rdecomp(unsigned char *, int, unsigned int *, int, int);
int fits_rdecomp_short(unsigned char *, int, unsigned short *, int, int);
int fits_rdecomp_byte(unsigned char *, int, unsigned char *, int, int);
}

// Keep external declarations outside any embedding application's codec namespace.
#include <memory>
#include <mutex>
#include <stdexcept>
#include <limits>
#include <utility>
#ifndef _WIN32
#include <sys/file.h>
#endif
#if defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__) || defined(__i386__)
#include <nmmintrin.h>
#ifdef _MSC_VER
#include <intrin.h>
#endif
#endif
