#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace bytee::render {

// Names a Surface, by what it is called. A default-constructed one names none.
class SurfaceId {
private:
    std::uint64_t hash_ = 0;

public:
    constexpr SurfaceId() noexcept = default;
    constexpr explicit SurfaceId(std::string_view name) noexcept
        : hash_(0xCBF29CE484222325) { // FNV-1a
        for (const char character : name) {
            hash_ = (hash_ ^ static_cast<unsigned char>(character)) * 0x100000001B3;
        }
    }

    [[nodiscard]] constexpr bool is_valid() const noexcept { return hash_ != 0; }
    friend constexpr bool operator==(SurfaceId, SurfaceId) noexcept = default;
};

// What a program decides itself about its materials: how they look, and how their meshes move. Functions in GLSL,
// compiled for every kind of material: CMake's bytee_render_add_surface() makes a Surface from their files
// (shaders/surface.glsl and surface_vertex.glsl say what is in them). Give all of them to create_renderer(), and name
// them in MaterialDesc::surface. Refers to the shaders, which are constants.
struct Surface {
    std::string_view name; // no two of a renderer share one
    std::span<const std::uint32_t> opaque;
    std::span<const std::uint32_t> masked;
    std::span<const std::uint32_t> transparent;
    std::span<const std::uint32_t> shadow; // the fragment shader of masked materials' shadows
    std::span<const std::uint32_t> vertex; // both empty: vertices stay where they are
    std::span<const std::uint32_t> shadow_vertex;

    [[nodiscard]] constexpr bool moves_vertices() const noexcept { return !vertex.empty(); }

    constexpr operator SurfaceId() const noexcept { return SurfaceId{name}; } // NOLINT: `.surface = surfaces::water`
};

inline constexpr std::uint32_t k_max_surfaces = 64; // of one renderer

} // namespace bytee::render
