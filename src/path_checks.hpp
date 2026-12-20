#pragma once
#include "task.hpp"


// Check whether a regular file exists without accepting symbolic links.
bool exists_safe(const Path &p) {
    auto s = fs::symlink_status(p);

    check(!fs::is_symlink(s) && (!fs::exists(s) || fs::is_regular_file(s)),
          "Non-regular file or symbolic link", 3);

    return fs::exists(s);
}
