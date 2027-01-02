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

// What a program decides itself about how its materials look: a function in GLSL, compiled for every kind of material.
// CMake's bytee_render_add_surface() makes one from a file (shaders/surface.glsl says what is in it); give all of them
// to create_renderer(), and name them in MaterialDesc::surface. Refers to the shaders, which are constants.
struct Surface {
    std::string_view name; // no two of a renderer share one
    std::span<const std::uint32_t> opaque;
    std::span<const std::uint32_t> masked;
    std::span<const std::uint32_t> transparent;
    std::span<const std::uint32_t> shadow; // of masked ones

    constexpr operator SurfaceId() const noexcept { return SurfaceId{name}; } // NOLINT: `.surface = surfaces::water`
};

inline constexpr std::uint32_t k_max_surfaces = 64; // of one renderer

} // namespace bytee::render
