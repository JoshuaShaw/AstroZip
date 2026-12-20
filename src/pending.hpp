#pragma once
#include "disk.hpp"

struct Pending {
    Task *job;
    std::future<std::unique_ptr<Temp>> result;
};


// Find completed work without letting a slow earlier file hold up publication and deletion.
std::optional<size_t> ready_pending(const std::deque<Pending> &pending) {
    for (size_t index = 0; index < pending.size(); ++index)
        if (pending[index].result.wait_for(std::chrono::milliseconds(0)) ==
            std::future_status::ready)
            return index;
    return {};
}
