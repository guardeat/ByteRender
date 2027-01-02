#pragma once

// Colors and textures made by formulas, for samples without files.

#include <bytee/math/scalar.hpp>
#include <bytee/math/vec.hpp>

#include <array>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace bytee::samples {

using Rgba = std::array<std::uint8_t, 4>;

// A square picture: calls function(u, v) for every texel; it returns the color.
template <std::invocable<float, float> Function_>
[[nodiscard]] std::vector<Rgba> paint(std::uint32_t size, Function_ function) {
    const auto to_fraction = [size](std::uint32_t texel) {
        return (static_cast<float>(texel) + 0.5f) / static_cast<float>(size);
    };
    std::vector<Rgba> pixels;
    pixels.reserve(std::size_t{size} * size);
    for (std::uint32_t y = 0; y < size; ++y) {
        for (std::uint32_t x = 0; x < size; ++x) {
            pixels.push_back(function(to_fraction(x), to_fraction(y)));
        }
    }
    return pixels;
}

// A bright color of the rainbow. `hue`: from 0 to 1 once through all of them, beginning with red.
[[nodiscard]] inline math::Vec3 color_of_hue(float hue) noexcept {
    const auto channel = [hue](float peak) { return 0.55f + 0.45f * std::cos((hue - peak) * math::k_two_pi); };
    return {channel(0.0f), channel(1.0f / 3.0f), channel(2.0f / 3.0f)};
}

} // namespace bytee::samples
