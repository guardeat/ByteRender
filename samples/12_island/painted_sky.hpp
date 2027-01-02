#pragma once

#include <bytee/math/vec.hpp>

#include <cstdint>
#include <vector>

// A summer sky with clouds as they are in picture books: a panorama for render::SkyTextureDesc.
struct PaintedSky {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<bytee::math::Vec3> pixels;
};

// `to_sun`: length 1.
[[nodiscard]] PaintedSky paint_sky(bytee::math::Vec3 to_sun);
