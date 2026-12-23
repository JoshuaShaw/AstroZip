#pragma once
#include <charconv>
#include <string_view>


// Allow automatic closing only after the complete cleanup report explicitly says zero retained.
struct GuiCleanupSummary {
    bool has_count = false;
    bool ended = false;
    unsigned long long retained = 0;


    // Consume only exact report records, failing closed on a malformed or incomplete summary.
    void observe(std::string_view line) {
        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        constexpr std::string_view PREFIX = "CLEANUP_RETAINED: ";
        if (line.starts_with(PREFIX)) {
            line.remove_prefix(PREFIX.size());
            unsigned long long count = 0;
            auto parsed = std::from_chars(line.data(), line.data() + line.size(), count);
            has_count = parsed.ec == std::errc{} && parsed.ptr == line.data() + line.size();
            retained = count;
            ended = false;
        } else if (line == "=== END CLEANUP RETAINED LIST ===")
            ended = has_count;
    }


    // Missing reports and any retained file must keep the result visible.
    bool can_close() const {
        return has_count && ended && retained == 0;
    }
};
