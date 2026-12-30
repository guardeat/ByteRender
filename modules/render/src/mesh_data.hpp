#pragma once

#include "gpu_types.hpp"

#include <bytee/core/result.hpp>
#include <bytee/render/bounds.hpp>
#include <bytee/render/mesh.hpp>

#include <span>
#include <vector>

namespace bytee::render::detail {

// A mesh split the way the GPU stores it.
struct PackedVertices {
    std::vector<math::Vec3> positions;
    std::vector<GpuVertexAttributes> attributes;
};

[[nodiscard]] core::Result<void> validate(const MeshDesc& desc);
[[nodiscard]] PackedVertices pack(std::span<const Vertex> vertices);
// Around the middle of the points' box: at most a little larger than the smallest sphere. Not for no points.
[[nodiscard]] Sphere bounding_sphere(std::span<const math::Vec3> points) noexcept;

} // namespace bytee::render::detail
