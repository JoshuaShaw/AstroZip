#pragma once
#include "common_types.hpp"

struct Failure : std::runtime_error {
    int code;


    // Store a diagnostic and its CLI exit code.
    Failure(string s, int c) : runtime_error(s), code(c) {
    }
};
