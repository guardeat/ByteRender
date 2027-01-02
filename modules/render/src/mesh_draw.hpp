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

inline constexpr std::uint32_t k_plain_surface = 0; // the library's own; the renderer's Surfaces follow

inline constexpr std::size_t k_alpha_modes = 3;
inline constexpr std::size_t k_drawn_sides = 3;
inline constexpr std::size_t k_variants_per_surface = k_alpha_modes * k_drawn_sides;

// Meshes that need another pipeline.
struct MeshVariant {
    AlphaMode alpha = AlphaMode::Opaque;
    DrawnSides sides = DrawnSides::Front;
    std::uint32_t surface = k_plain_surface; // place in the renderer's list

    [[nodiscard]] constexpr std::size_t index() const noexcept {
        return std::size_t{surface} * k_variants_per_surface + static_cast<std::size_t>(alpha) * k_drawn_sides +
               static_cast<std::size_t>(sides);
    }
    friend constexpr bool operator==(const MeshVariant&, const MeshVariant&) noexcept = default;
};

// The variant with this index().
[[nodiscard]] constexpr MeshVariant variant_at(std::size_t index) noexcept {
    return {.alpha = static_cast<AlphaMode>(index % k_variants_per_surface / k_drawn_sides),
            .sides = static_cast<DrawnSides>(index % k_drawn_sides),
            .surface = static_cast<std::uint32_t>(index / k_variants_per_surface)};
}

[[nodiscard]] constexpr bool is_mirrored(const math::Transform& transform) noexcept {
    return transform.scale.x * transform.scale.y * transform.scale.z < 0.0f;
}

// What drawing must know about a material before the GPU does.
struct SurfaceTraits {
    AlphaMode alpha = AlphaMode::Opaque;
    bool two_sided = false;
    float opacity = 1.0f;
    std::uint32_t surface = k_plain_surface;
    float max_offset = 0.0f; // of its vertices, in the world
};

[[nodiscard]] constexpr MeshVariant variant_of(const SurfaceTraits& surface, bool mirrored) noexcept {
    const DrawnSides one_side = mirrored ? DrawnSides::Back : DrawnSides::Front;
    return {
        .alpha = surface.alpha, .sides = surface.two_sided ? DrawnSides::Both : one_side, .surface = surface.surface};
}

// False: nothing of it can be seen.
[[nodiscard]] constexpr bool shows(const SurfaceTraits& surface, math::Vec4 tint) noexcept {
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

// One draw command: visible objects of one batch.
struct MeshDraw {
    MeshGeometry geometry;
    MeshVariant variant;
    std::uint32_t first_instance = 0; // in the view's list of visible instances
    std::uint32_t instance_count = 0;
};

} // namespace bytee::render::detail
