#pragma once

#include "range_allocator.hpp"

#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>

#include <cstdint>
#include <deque>
#include <optional>

namespace bytee::render::detail {

// Where a mesh lies: in one page, vertices and indices next to those of other meshes.
struct GeometryRange {
    std::uint32_t page = 0;
    Range vertices;
    Range indices;
};

// GPU memory for meshes, in pages of three buffers: positions (all that shadows need), attributes and indices. Pages
// are never moved or resized, so meshes can come while others are drawn; a mesh too large for a page gets one of its
// own.
class GeometryStore {
public:
    struct Page {
        gpu::Buffer positions;
        gpu::Buffer attributes;
        gpu::Buffer indices;
        std::uint64_t positions_address = 0;
        std::uint64_t attributes_address = 0;
        RangeAllocator free_vertices;
        RangeAllocator free_indices;
    };

private:
    std::deque<Page> pages_; // a deque: threads that upload hold a reference to their page

public:
    [[nodiscard]] std::optional<GeometryRange> allocate(std::uint32_t vertex_count,
                                                        std::uint32_t index_count); // none: no page has room
    // `page`: from create_page(), for a mesh of this size.
    [[nodiscard]] GeometryRange allocate_in_new(Page page, std::uint32_t vertex_count, std::uint32_t index_count);
    void free(const GeometryRange& range);
    [[nodiscard]] const Page& page(std::uint32_t index) const noexcept { return pages_[index]; }
};

// Large enough for a mesh of this size, and for many more if it is small.
[[nodiscard]] core::Result<GeometryStore::Page> create_page(gpu::Device& device, std::uint32_t vertex_count,
                                                            std::uint32_t index_count);

} // namespace bytee::render::detail
