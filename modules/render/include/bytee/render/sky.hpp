#pragma once

#include <bytee/math/vec.hpp>
#include <bytee/render/ids.hpp>

#include <cstdint>
#include <span>
#include <string_view>

namespace bytee::render {

// What surrounds the world: it is seen where nothing is drawn, mirrored by what is smooth, and lights everything from
// all sides. Up is +y.
//
// Without a texture it is computed from the frame's sun: blue at noon, red in the evening, dark once the sun is below
// the horizon (or when there is none). The sun's light passes through the same air: it reddens too, and sets.
struct Sky {
    SkyTextureId texture; // none: computed
    float intensity = 1.0f;

    // Of the computed sky only.
    float haze = 0.3f;                      // 0: the clearest air, 1: milky
    math::Vec3 ground{0.25f, 0.24f, 0.22f}; // color of the land below the horizon; light bounces off it
};

// What Assets::add_sky_texture() reads; nothing is kept. A panorama: the usual form of HDR pictures of skies, twice as
// wide as high. Its center is what a camera without rotation looks at (-z), with +x to the right of it.
struct SkyTextureDesc {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::span<const math::Vec3> pixels; // linear light, top row first
    std::string_view debug_name;
};

} // namespace bytee::render
