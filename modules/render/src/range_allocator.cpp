#include "range_allocator.hpp"

#include <bytee/core/assert.hpp>

#include <algorithm>
#include <iterator>

namespace bytee::render::detail {

RangeAllocator::RangeAllocator(std::uint32_t capacity) {
    if (capacity > 0) {
        gaps_.push_back({.first = 0, .count = capacity});
    }
}

std::optional<Range> RangeAllocator::allocate(std::uint32_t count) {
    BYTEE_ASSERT(count > 0, "RangeAllocator: empty range");
    const auto gap = std::ranges::find_if(gaps_, [count](Range candidate) { return candidate.count >= count; });
    if (gap == gaps_.end()) {
        return std::nullopt;
    }
    const Range range{.first = gap->first, .count = count};
    gap->first += count;
    gap->count -= count;
    if (gap->count == 0) {
        gaps_.erase(gap);
    }
    return range;
}

void RangeAllocator::free(Range range) {
    auto next = std::ranges::lower_bound(gaps_, range.first, {}, &Range::first);
    BYTEE_ASSERT(next == gaps_.end() || range.first + range.count <= next->first, "RangeAllocator: freed twice");
    BYTEE_ASSERT(next == gaps_.begin() || std::prev(next)->first + std::prev(next)->count <= range.first,
                 "RangeAllocator: freed twice");
    const bool touches_next = next != gaps_.end() && range.first + range.count == next->first;
    const bool touches_previous =
        next != gaps_.begin() && std::prev(next)->first + std::prev(next)->count == range.first;
    if (touches_previous) {
        const auto previous = std::prev(next);
        previous->count += range.count + (touches_next ? next->count : 0);
        if (touches_next) {
            gaps_.erase(next);
        }
    } else if (touches_next) {
        next->first = range.first;
        next->count += range.count;
    } else {
        gaps_.insert(next, range);
    }
}

std::uint32_t RangeAllocator::free_count() const noexcept {
    std::uint32_t count = 0;
    for (const Range gap : gaps_) {
        count += gap.count;
    }
    return count;
}

} // namespace bytee::render::detail
