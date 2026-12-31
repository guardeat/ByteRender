#include "geometry_store.hpp"

#include "gpu_types.hpp"

#include <algorithm>
#include <optional>
#include <utility>

namespace bytee::render::detail {

namespace {

constexpr std::uint32_t k_page_vertices = 1u << 18;
constexpr std::uint32_t k_page_indices = 1u << 20;

core::Result<GeometryStore::Page> create_page(gpu::Device& device, std::uint32_t vertices, std::uint32_t indices) {
    using enum gpu::BufferUsage;
    core::Result<gpu::Buffer> positions = device.create_buffer({.size = std::uint64_t{vertices} * sizeof(math::Vec3),
                                                                .usage = Storage | CopyDst | CopySrc,
                                                                .debug_name = "mesh positions"});
    if (!positions) {
        return std::move(positions).error();
    }
    core::Result<gpu::Buffer> attributes =
        device.create_buffer({.size = std::uint64_t{vertices} * sizeof(GpuVertexAttributes),
                              .usage = Storage | CopyDst | CopySrc,
                              .debug_name = "mesh attributes"});
    if (!attributes) {
        return std::move(attributes).error();
    }
    core::Result<gpu::Buffer> index_buffer =
        device.create_buffer({.size = std::uint64_t{indices} * sizeof(std::uint32_t),
                              .usage = Index | CopyDst | CopySrc,
                              .debug_name = "mesh indices"});
    if (!index_buffer) {
        return std::move(index_buffer).error();
    }
    const std::uint64_t positions_address = device.info(*positions).device_address;
    const std::uint64_t attributes_address = device.info(*attributes).device_address;
    return GeometryStore::Page{.positions = std::move(*positions),
                               .attributes = std::move(*attributes),
                               .indices = std::move(*index_buffer),
                               .positions_address = positions_address,
                               .attributes_address = attributes_address,
                               .free_vertices = RangeAllocator{vertices},
                               .free_indices = RangeAllocator{indices}};
}

std::optional<GeometryRange> allocate_in(GeometryStore::Page& page, std::uint32_t index, std::uint32_t vertex_count,
                                         std::uint32_t index_count) {
    const std::optional<Range> vertices = page.free_vertices.allocate(vertex_count);
    if (!vertices) {
        return std::nullopt;
    }
    const std::optional<Range> indices = page.free_indices.allocate(index_count);
    if (!indices) {
        page.free_vertices.free(*vertices);
        return std::nullopt;
    }
    return GeometryRange{.page = index, .vertices = *vertices, .indices = *indices};
}

} // namespace

core::Result<GeometryRange> GeometryStore::allocate(gpu::Device& device, std::uint32_t vertex_count,
                                                    std::uint32_t index_count) {
    for (std::uint32_t i = 0; i < pages_.size(); ++i) {
        if (const std::optional<GeometryRange> range = allocate_in(pages_[i], i, vertex_count, index_count)) {
            return *range;
        }
    }
    core::Result<Page> page =
        create_page(device, std::max(k_page_vertices, vertex_count), std::max(k_page_indices, index_count));
    if (!page) {
        return std::move(page).error();
    }
    pages_.push_back(std::move(*page));
    return *allocate_in(pages_.back(), static_cast<std::uint32_t>(pages_.size() - 1), vertex_count, index_count);
}

void GeometryStore::free(const GeometryRange& range) {
    pages_[range.page].free_vertices.free(range.vertices);
    pages_[range.page].free_indices.free(range.indices);
}

} // namespace bytee::render::detail
