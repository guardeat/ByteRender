#pragma once

#include "culling.hpp"
#include "light_shadows.hpp"

#include <bytee/math/vec.hpp>
#include <bytee/render/frame.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace bytee::render::detail {

inline constexpr std::uint32_t k_max_view_lights = 1024;
inline constexpr std::uint32_t k_light_tiles_x = 16;
inline constexpr std::uint32_t k_light_tiles_y = 9;
inline constexpr std::uint32_t k_light_slices = 128;
inline constexpr std::uint32_t k_slices_per_doubling = 8; // of the distance, beginning at the near plane

inline constexpr std::uint32_t k_tile_word_bits = 32;

struct GpuLight { // shaders/lights.glsl
    math::Vec3 position;
    float range = 0.0f;
    math::Vec3 color; // times intensity
    float cone_scale = 0.0f;
    math::Vec3 direction;     // the way its light travels
    float cone_offset = 1.0f; // brightness: (cos(angle) * scale + offset)^2, clamped; always 1 for point lights
    std::uint32_t first_shadow_map = 0;
    std::uint32_t shadow_map_count = 0; // 0: casts no shadows; 6: one for each direction
};
static_assert(sizeof(GpuLight) == 56);

// Which lights reach which part of a picture. The lights are sorted by distance. A tile of the picture has one bit for
// each light that touches it; a slice of the distance knows the first and the last light in it. A pixel asks the lights
// that are in both: no lists that could overflow.
struct GpuLightGrid { // shaders/lights.glsl
    struct Slice {
        std::uint16_t first = 0xFFFF; // after `last`: none
        std::uint16_t last = 0;
    };
    using Tile = std::array<std::uint32_t, k_max_view_lights / k_tile_word_bits>;

    std::array<Slice, k_light_slices> slices;
    std::array<Tile, std::size_t{k_light_tiles_x} * k_light_tiles_y> tiles;
};

class LightGrid {
private:
    struct Candidate {           // a light whose sphere the view touches
        std::uint32_t light = 0; // point lights of the frame, then its spot lights
        float depth = 0.0f;
    };

    std::vector<Candidate> candidates_;
    std::vector<GpuLight> lights_;
    GpuLightGrid grid_;
    std::uint32_t dropped_ = 0;

public:
    // `view`: that of a camera. `shadows`: those of the frame.
    void build(const Frame& frame, const CullVolume& view, const LightShadows& shadows);

    [[nodiscard]] std::span<const GpuLight> lights() const noexcept { return lights_; }
    [[nodiscard]] const GpuLightGrid& grid() const noexcept { return grid_; }
    // Lights left out, the farthest ones, because the view has more than k_max_view_lights.
    [[nodiscard]] std::uint32_t dropped() const noexcept { return dropped_; }

private:
    void find_candidates(const Frame& frame, const CullVolume& view);
    void mark(std::uint32_t index, const CullVolume& view);
};

[[nodiscard]] std::uint32_t light_slice(float depth, float near_depth) noexcept;

} // namespace bytee::render::detail
