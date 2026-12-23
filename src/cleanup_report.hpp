#pragma once
#include "opt.hpp"
#include <exception>
#include <map>


// Retain exact paths until deletion succeeds, including early exits and cancellation.
class CleanupReport {
    static constexpr const char *PENDING_REASON = "Not deleted before the cleanup run stopped";
    bool enabled;
    bool scanned = false;
    bool preview;
    Path root;
    std::map<Path, string> retained;

  public:
    // Scope the report to explicit cleanup operations, leaving conversions unchanged.
    explicit CleanupReport(const Opt &options)
        : enabled(options.clean()), preview(options.dry), root(options.root) {
    }


    // Register a candidate before any verification or deletion can fail.
    void add(const Path &path) {
        if (enabled)
            retained.try_emplace(fs::absolute(path), preview ? "Preview only; no deletion requested"
                                                           : PENDING_REASON);
    }


    // Record an explicit reason without discarding previously discovered candidates.
    void skip(const Path &path, const string &reason) {
        if (enabled)
            retained[fs::absolute(path)] = reason;
    }


    // Remove only a path whose guarded deletion actually succeeded.
    void deleted(const Path &path) {
        if (enabled)
            retained.erase(fs::absolute(path));
    }


    // Distinguish a complete inventory from a scan interrupted by an error or cancellation.
    void scan_complete() {
        scanned = true;
    }


    // Give pending valid pairs the batch-wide reason without hiding specific file failures.
    void abort(const string &reason) {
        if (enabled)
            for (auto &[path, value] : retained)
                if (value == PENDING_REASON)
                    value = reason;
    }


    // Always end cleanup with a searchable list; never throw from exception unwinding.
    ~CleanupReport() noexcept {
        if (!enabled)
            return;
        try {
            if (!scanned)
                retained[root] = "Scan incomplete; additional unlisted files may remain under this path";
            report("\n=== CLEANUP RETAINED / NOT PROCESSED ===");
            report("CLEANUP_RETAINED: ", retained.size());
            for (const auto &[path, reason] : retained)
                report("RETAINED ", name(path), " | ", reason);
            if (retained.empty())
                report("No cleanup candidates remain in the retained list.");
            report("=== END CLEANUP RETAINED LIST ===");
        } catch (...) {
            // Output failures cannot turn a failed cleanup into an unhandled destructor exception.
        }
    }
};
