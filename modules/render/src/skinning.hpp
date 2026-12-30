#pragma once

#include "gpu_types.hpp"

#include <bytee/math/mat.hpp>
#include <bytee/render/bounds.hpp>
#include <bytee/render/mesh.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace bytee::render::detail {

// Around the vertices each joint moves, before it moves them. None: the joint moves no vertex.
using JointBounds = std::vector<std::optional<Sphere>>;

// Of a valid mesh with a skin.
[[nodiscard]] JointBounds compute_joint_bounds(const MeshDesc& desc);
[[nodiscard]] std::vector<GpuSkinVertex> pack_skin(std::span<const SkinVertex> skin);

// Around the mesh in this pose: a skinned vertex lies between where its joints would put it. `joints`: at least one per
// entry of `bounds`.
[[nodiscard]] Sphere posed_bounds(const JointBounds& bounds, std::span<const math::Mat4> joints) noexcept;

// One mesh in one pose, to be computed on the GPU.
struct SkinJob {
    std::uint64_t positions = 0; // device addresses: of the mesh
    std::uint64_t attributes = 0;
    std::uint64_t skin = 0;
    std::uint32_t vertex_count = 0;
    std::uint32_t first_joint = 0;
    std::uint32_t first_output = 0; // vertex
};

} // namespace bytee::render::detail
