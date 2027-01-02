#pragma once

#include "geometry_store.hpp"
#include "packed_mesh.hpp"
#include "skinning.hpp"

#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>
#include <bytee/render/bounds.hpp>

#include <cstdint>
#include <optional>

namespace bytee::render::detail {

struct MeshSkin {
    gpu::Buffer vertices;
    std::uint64_t address = 0;
    JointBounds joint_bounds;
};

// A mesh on the GPU.
struct Mesh {
    GeometryRange geometry;
    Sphere bounds;                // as it was added
    std::optional<MeshSkin> skin; // none: it cannot be posed
};

// Fills `range` of a page, which has the mesh's size.
[[nodiscard]] core::Result<void> upload_geometry(gpu::Device& device, const GeometryStore::Page& page,
                                                 const GeometryRange& range, const PackedMesh& mesh);
[[nodiscard]] core::Result<MeshSkin> upload_skin(gpu::Device& device, const PackedSkin& skin);

} // namespace bytee::render::detail
