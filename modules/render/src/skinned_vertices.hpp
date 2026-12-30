#pragma once

#include "mesh_draw.hpp"

#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>

#include <cstdint>

namespace bytee::render::detail {

// Where the GPU puts the vertices of all visible characters. Every frame overwrites the last one's, so one buffer does;
// it grows when it must.
class SkinnedVertices {
private:
    gpu::Buffer buffer_;
    std::uint32_t capacity_ = 0; // vertices

public:
    [[nodiscard]] core::Result<void> reserve(gpu::Device& device, std::uint32_t vertex_count);
    [[nodiscard]] gpu::BufferHandle buffer() const noexcept { return buffer_; }
    // Positions, then attributes. After a reserve().
    [[nodiscard]] VertexSource source(const gpu::Device& device) const noexcept;
};

} // namespace bytee::render::detail
