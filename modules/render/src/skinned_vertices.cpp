#include "skinned_vertices.hpp"

#include "gpu_types.hpp"

#include <algorithm>
#include <utility>

namespace bytee::render::detail {

namespace {
constexpr std::uint32_t k_min_capacity = 1u << 14;
} // namespace

core::Result<void> SkinnedVertices::reserve(gpu::Device& device, std::uint32_t vertex_count) {
    if (vertex_count <= capacity_) {
        return {};
    }
    const std::uint32_t capacity = std::max({k_min_capacity, vertex_count, capacity_ * 2});
    core::Result<gpu::Buffer> buffer =
        device.create_buffer({.size = std::uint64_t{capacity} * (sizeof(math::Vec3) + sizeof(GpuVertexAttributes)),
                              .usage = gpu::BufferUsage::Storage,
                              .debug_name = "skinned vertices"});
    if (!buffer) {
        return std::move(buffer).error();
    }
    buffer_ = std::move(*buffer);
    capacity_ = capacity;
    return {};
}

VertexSource SkinnedVertices::source(const gpu::Device& device) const noexcept {
    const std::uint64_t positions = device.info(buffer_).device_address;
    return {.positions = positions, .attributes = positions + std::uint64_t{capacity_} * sizeof(math::Vec3)};
}

} // namespace bytee::render::detail
