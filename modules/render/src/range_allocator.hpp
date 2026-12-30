#pragma once

#include <cstdint>
#include <optional>
#include <vector>

namespace bytee::render::detail {

struct Range {
    std::uint32_t first = 0;
    std::uint32_t count = 0;

    friend bool operator==(Range, Range) = default;
};

// Hands out parts of [0, capacity): the first gap that is large enough. For things that live long; not for hot paths.
class RangeAllocator {
private:
    std::vector<Range> gaps_; // sorted, never touching each other

public:
    explicit RangeAllocator(std::uint32_t capacity);

    [[nodiscard]] std::optional<Range> allocate(std::uint32_t count); // none: no gap is large enough
    void free(Range range);
    [[nodiscard]] std::uint32_t free_count() const noexcept;
};

} // namespace bytee::render::detail
