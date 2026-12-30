#pragma once

#include "culling.hpp"

#include <bytee/math/mat.hpp>
#include <bytee/math/vec.hpp>
#include <bytee/render/camera.hpp>

#include <array>
#include <cstdint>

namespace bytee::render::detail {

inline constexpr std::uint32_t k_cascade_count = 4;

// Sun shadows for one slice of what a camera sees, the first slice being the nearest. Neighboring slices overlap
// between `blend_start` and `end` (distances along the view direction), where one fades into the next.
struct Cascade {
    math::Mat4 world_to_shadow; // clip space of its shadow map; depth 1 is towards the sun
    CullVolume casters;         // what can throw a shadow into the slice
    float blend_start = 0.0f;
    float end = 0.0f;
    float texel_size = 0.0f; // world units
};

struct CascadeSettings {
    float distance = 100.0f;         // from the camera to where shadows end; beyond its near plane
    std::uint32_t resolution = 2048; // texels per side of one cascade
};

// `to_sun` has length 1. Each shadow map covers a sphere around its slice, so its size does not depend on where the
// camera looks, and moves in whole texels: shadow edges stay still while the camera moves.
[[nodiscard]] std::array<Cascade, k_cascade_count> fit_cascades(const Camera& camera, float aspect, math::Vec3 to_sun,
                                                                const CascadeSettings& settings) noexcept;

} // namespace bytee::render::detail
