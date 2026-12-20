#pragma once
#include "sample_utilities.hpp"

struct Pool {
    std::mutex m;
    std::condition_variable cv;
    bool done = false;
    std::deque<std::function<void()>> q;
    std::vector<std::thread> workers;
    // Working budget constrains prefetch buffers as well as file-controller selection.
    const U MEMORY_BUDGET;
    std::atomic<unsigned> active_files{0};
    // Task occupancy counters measure service/wait behavior, not operating-system CPU usage.
    std::atomic<unsigned> active_jobs{0}, peak_jobs{0};
    std::atomic<U> completed_jobs{0}, busy_ns{0}, queue_peak{0};


    // Start the requested number of queue-driven codec workers.
    explicit Pool(unsigned n, U memory_budget = 0)
        : MEMORY_BUDGET(memory_budget ? memory_budget : U(n) * 64 * MEBIBYTE) {
        try {
            while (n--)
                workers.emplace_back([this] {
                    for (;;) {
                        std::unique_lock lock(m);

                        cv.wait(lock, [&] { return done || !q.empty(); });

                        if (q.empty())
                            return;

                        auto f = std::move(q.front());

                        q.pop_front();
                        lock.unlock();
                        unsigned active = active_jobs.fetch_add(1) + 1;
                        unsigned peak = peak_jobs.load();
                        while (active > peak && !peak_jobs.compare_exchange_weak(peak, active)) {
                        }
                        auto started = std::chrono::steady_clock::now();
                        f();
                        busy_ns += elapsed_ns(started);
                        ++completed_jobs;
                        --active_jobs;
                    }
                });
        } catch (...) {
            stop();
            throw;
        }
    }


    // Queue one callable on the shared codec pool and return its future.
    template <class F> auto run(F f) {
        auto t = std::make_shared<std::packaged_task<decltype(f())()>>(std::move(f));
        auto result = t->get_future();

        {
            std::lock_guard lock(m);

            q.emplace_back([t] { (*t)(); });
            queue_peak.store(std::max(queue_peak.load(), U(q.size())));
        }
        cv.notify_one();

        return result;
    }


    // Keep a second wave ready while completed blocks await ordered output; reclaim slots on tails.
    unsigned block_window(unsigned total, U block_bytes = BLOCK_SIZE) const {
        // Two waves hide reader/controller work without increasing the codec worker count.
        constexpr U PREFETCH_WAVES = 2;
        unsigned files = std::max(1u, active_files.load());
        U target = U(total) * PREFETCH_WAVES;
        target = target / files + (target % files != 0);
        // Reserve four block-sized units per slot for input, output and codec working storage.
        U memory_slots = MEMORY_BUDGET / files / (4 * std::max<U>(1, block_bytes));
        return static_cast<unsigned>(std::max<U>(1, std::min(target, memory_slots)));
    }


    // Snapshot queued and running tasks for low-frequency performance diagnostics.
    std::pair<unsigned, U> occupancy() {
        std::lock_guard lock(m);
        return {active_jobs.load(), U(q.size())};
    }


    // Wake workers, finish queued work and join all worker threads.
    void stop() {
        {
            std::lock_guard lock(m);

            done = true;
        }
        cv.notify_all();
        for (auto &t : workers)
            t.join();
    }


    // Release owned resources when this scope ends.
    ~Pool() {
        stop();
    }
};
