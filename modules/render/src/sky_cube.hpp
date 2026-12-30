#pragma once

#include <bytee/render/sky.hpp>

#include <array>
#include <cstdint>
#include <vector>

namespace bytee::render::detail {

using HalfColor = std::array<std::uint16_t, 4>; // half floats

struct SkyCube {
    std::uint32_t size = 0;        // of a face, in pixels
    std::vector<HalfColor> pixels; // face after face, in the order of gpu::CubeFace
};

// A panorama has most of its pixels where it shows the least, at the poles. A cube spreads them evenly, and smaller
// versions of it are right in every direction. `desc` is valid.
[[nodiscard]] SkyCube to_cube(const SkyTextureDesc& desc);

// Rounded down; what is too large (or not a number) becomes the nearest number there is (or 0). For light: not
// negative.
[[nodiscard]] std::uint16_t to_half(float value) noexcept;

} // namespace bytee::render::detail
