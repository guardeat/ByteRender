#pragma once

#include <bytee/gpu/handles.hpp>
#include <bytee/math/transform.hpp>

#include <cstdint>
#include <optional>

namespace bytee::render::detail {

// Meshes that need another pipeline. A mirrored mesh (negative scale) shows the backs of its triangles.
enum class MeshVariant : std::uint8_t { Regular, Mirrored };
inline constexpr std::uint32_t k_mesh_variant_count = 2;

[[nodiscard]] constexpr MeshVariant variant_of(const math::Transform& transform) noexcept {
    const bool mirrored = transform.scale.x * transform.scale.y * transform.scale.z < 0.0f;
    return mirrored ? MeshVariant::Mirrored : MeshVariant::Regular;
}

// Buffers of vertices, by device address.
struct VertexSource {
    std::uint64_t positions = 0;
    std::uint64_t attributes = 0;
};

// Where the GPU finds a mesh.
struct MeshGeometry {
    std::uint32_t page = 0; // meshes of one page share their buffers
    gpu::BufferHandle indices;
    std::optional<VertexSource> vertices; // none: the frame's skinned vertices
    std::uint32_t first_index = 0;
    std::uint32_t index_count = 0;
    std::uint32_t first_vertex = 0;
};

// One draw command: every visible object of one mesh.
struct MeshDraw {
    MeshGeometry geometry;
    MeshVariant variant = MeshVariant::Regular;
    std::uint32_t first_instance = 0; // in the view's list of visible instances
    std::uint32_t instance_count = 0;
};

} // namespace bytee::render::detail
