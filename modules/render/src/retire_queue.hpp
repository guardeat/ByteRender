#pragma once

#include <concepts>
#include <cstdint>
#include <utility>
#include <vector>

namespace bytee::render::detail {

// Things that are gone for the user but not yet for the GPU.
template <class Value_>
class RetireQueue {
private:
    struct Entry {
        Value_ value;
        std::uint64_t last_draw = 0; // that may use it
    };
    std::vector<Entry> entries_;

public:
    void push(Value_ value, std::uint64_t last_draw) { entries_.push_back({std::move(value), last_draw}); }

    // Hands over and forgets what only draws up to `finished_draw` used.
    template <class Function_>
        requires std::invocable<Function_&, Value_&>
    void release(std::uint64_t finished_draw, Function_ function) {
        std::erase_if(entries_, [&](Entry& entry) {
            const bool finished = entry.last_draw <= finished_draw;
            if (finished) {
                function(entry.value);
            }
            return finished;
        });
    }
};

} // namespace bytee::render::detail
