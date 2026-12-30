#include "range_allocator.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <random>
#include <vector>

using bytee::render::detail::Range;
using bytee::render::detail::RangeAllocator;

TEST_CASE("Ranges are handed out from the front and join again when freed") {
    RangeAllocator allocator{100};
    const Range a = allocator.allocate(30).value();
    const Range b = allocator.allocate(30).value();
    const Range c = allocator.allocate(40).value();
    CHECK(a == Range{0, 30});
    CHECK(b == Range{30, 30});
    CHECK_FALSE(allocator.allocate(1).has_value());

    allocator.free(a);
    allocator.free(c);
    CHECK_FALSE(allocator.allocate(41).has_value()); // 70 are free, but not in one piece
    allocator.free(b);
    CHECK(allocator.allocate(100) == Range{0, 100});
}

TEST_CASE("Ranges in use never overlap, and none are lost") {
    constexpr std::uint32_t k_capacity = 1000;
    RangeAllocator allocator{k_capacity};
    std::vector<int> owners(k_capacity, 0); // how many ranges cover each place
    std::vector<Range> used;
    std::mt19937 random{7}; // NOLINT: the same numbers every time
    const auto pick = [&random](std::uint32_t count) { return static_cast<std::uint32_t>(random() % count); };
    const auto mark = [&owners](Range range, int by) {
        for (std::uint32_t i = range.first; i < range.first + range.count; ++i) {
            owners[i] += by;
        }
    };
    for (int step = 0; step < 5000; ++step) {
        if (pick(2) == 0) {
            if (const auto range = allocator.allocate(1 + pick(50))) {
                mark(*range, 1);
                used.push_back(*range);
            }
        } else if (!used.empty()) {
            std::swap(used[pick(static_cast<std::uint32_t>(used.size()))], used.back());
            mark(used.back(), -1);
            allocator.free(used.back());
            used.pop_back();
        }
        REQUIRE(std::ranges::max(owners) <= 1);
        REQUIRE(allocator.free_count() == std::ranges::count(owners, 0));
    }
    for (const Range range : used) {
        allocator.free(range);
    }
    CHECK(allocator.allocate(k_capacity).has_value());
}
