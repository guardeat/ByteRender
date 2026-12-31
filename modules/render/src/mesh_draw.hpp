#pragma once

#include <bytee/gpu/handles.hpp>
#include <bytee/math/transform.hpp>
#include <bytee/render/material.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>

namespace bytee::render::detail {

// Which sides of the triangles are drawn. A mirrored mesh (negative scale) shows the backs of its triangles.
enum class DrawnSides : std::uint8_t { Front, Back, Both };

// Meshes that need another pipeline.
struct MeshVariant {
    AlphaMode alpha = AlphaMode::Opaque;
    DrawnSides sides = DrawnSides::Front;

    [[nodiscard]] constexpr std::size_t index() const noexcept {
        return static_cast<std::size_t>(alpha) * 3 + static_cast<std::size_t>(sides);
    }
    friend constexpr bool operator==(const MeshVariant&, const MeshVariant&) noexcept = default;
};
inline constexpr std::size_t k_mesh_variant_count = 9;

// The variant with this index().
[[nodiscard]] constexpr MeshVariant variant_at(std::size_t index) noexcept {
    return {.alpha = static_cast<AlphaMode>(index / 3), .sides = static_cast<DrawnSides>(index % 3)};
}

[[nodiscard]] constexpr bool is_mirrored(const math::Transform& transform) noexcept {
    return transform.scale.x * transform.scale.y * transform.scale.z < 0.0f;
}

// What drawing must know about a material before the GPU does.
struct Surface {
    AlphaMode alpha = AlphaMode::Opaque;
    bool two_sided = false;
    float opacity = 1.0f;
};

[[nodiscard]] constexpr MeshVariant variant_of(const Surface& surface, bool mirrored) noexcept {
    const DrawnSides one_side = mirrored ? DrawnSides::Back : DrawnSides::Front;
    return {.alpha = surface.alpha, .sides = surface.two_sided ? DrawnSides::Both : one_side};
}

// False: nothing of it can be seen.
[[nodiscard]] constexpr bool shows(const Surface& surface, math::Vec4 tint) noexcept {
    return surface.alpha != AlphaMode::Transparent || surface.opacity * tint.w > 0.0f;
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
    MeshVariant variant;
    std::uint32_t first_instance = 0; // in the view's list of visible instances
    std::uint32_t instance_count = 0;
};

} // namespace bytee::render::detail
