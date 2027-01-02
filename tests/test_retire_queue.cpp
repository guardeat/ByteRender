#include "retire_queue.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <vector>

namespace detail = bytee::render::detail;

TEST_CASE("Things are released once the last draw that may use them is finished, and only once") {
    detail::RetireQueue<int> queue;
    queue.push(1, 4);
    queue.push(2, 5);
    queue.push(3, 4);
    std::vector<int> released;
    const auto finish = [&](std::uint64_t draw) {
        released.clear();
        queue.release(draw, [&](int value) { released.push_back(value); });
        return released;
    };
    CHECK(finish(3).empty());
    CHECK(finish(4) == std::vector{1, 3});
    CHECK(finish(4).empty());
    CHECK(finish(7) == std::vector{2});
}
