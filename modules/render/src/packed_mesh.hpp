#pragma once

#include "mesh_data.hpp"
#include "skinning.hpp"

#include <optional>
#include <vector>

namespace bytee::render::detail {

struct PackedSkin {
    std::vector<GpuSkinVertex> vertices;
    JointBounds joint_bounds;
};

// Everything there is to know about a mesh, as the GPU will have it.
struct PackedMesh {
    PackedVertices vertices;
    std::vector<std::uint32_t> indices;
    std::optional<PackedSkin> skin;
    Sphere bounds;
};

[[nodiscard]] PackedMesh pack_mesh(const MeshDesc& desc); // valid
// For packed meshes that come from a file: what the GPU must be able to rely on.
[[nodiscard]] bool is_valid(const PackedMesh& mesh) noexcept;

} // namespace bytee::render::detail
