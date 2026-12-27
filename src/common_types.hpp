#pragma once
#include "core_includes.hpp"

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
