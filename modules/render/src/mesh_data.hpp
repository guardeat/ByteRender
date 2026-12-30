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

[[nodiscard]] bool is_finite(const math::Transform& transform) noexcept;
[[nodiscard]] bool is_finite(const Sphere& sphere) noexcept;
[[nodiscard]] core::Result<void> validate(const MeshDesc& desc);
// Of a valid mesh.
[[nodiscard]] PackedVertices pack(const MeshDesc& desc);
// One per vertex, averaged over its triangles. Where the UVs say nothing: any direction along the surface.
[[nodiscard]] std::vector<math::Vec4> compute_tangents(const MeshDesc& desc);
// Around the middle of the points' box: at most a little larger than the smallest sphere. Not for no points.
[[nodiscard]] Sphere bounding_sphere(std::span<const math::Vec3> points) noexcept;

} // namespace bytee::render::detail
