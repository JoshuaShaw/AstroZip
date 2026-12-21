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
#define NOMINMAX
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
namespace fs = std::filesystem;
using Path = fs::path;
using U = uint64_t;
using B = std::vector<uint8_t>;
using View = std::span<const uint8_t>;
using namespace std::string_literals;
using std::string;


// Binary byte units and independently decodable raw block size.
constexpr U MEBIBYTE = 1048576, BLOCK_SIZE = 4 * MEBIBYTE;


// Signal handler state shared by cancellation checkpoints.
volatile std::sig_atomic_t g_interrupted = 0;

#ifdef _WIN32
// Borrowed per-run GUI cancellation event, read only at cooperative checkpoints.
HANDLE g_gui_cancel_event = nullptr;
#endif
