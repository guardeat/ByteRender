// Panoramas as cubes: every direction keeps its color.

#include "sky_cube.hpp"

#include <bytee/gpu/cube.hpp>

#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace gpu = bytee::gpu;
namespace math = bytee::math;
namespace render = bytee::render;
namespace detail = bytee::render::detail;

namespace {

float from_half(std::uint16_t half) {
    const int exponent = half >> 10u;
    const auto fraction = static_cast<float>(half & 0x3FFu) / 1024.0f;
    return exponent == 0 ? std::ldexp(fraction, -14) : std::ldexp(1.0f + fraction, exponent - 15);
}

math::Vec3 center_of(const detail::SkyCube& cube, gpu::CubeFace face) {
    const std::size_t first = std::size_t{gpu::cube_face_layer(face)} * cube.size * cube.size;
    const detail::HalfColor& pixel = cube.pixels[first + std::size_t{cube.size / 2} * cube.size + cube.size / 2];
    return {from_half(pixel[0]), from_half(pixel[1]), from_half(pixel[2])};
}

// Each pixel holds the direction it shows, moved into 0..1.
std::vector<math::Vec3> panorama_of_directions(std::uint32_t width, std::uint32_t height) {
    std::vector<math::Vec3> pixels;
    for (std::uint32_t y = 0; y < height; ++y) {
        for (std::uint32_t x = 0; x < width; ++x) {
            const float around = ((static_cast<float>(x) + 0.5f) / static_cast<float>(width) - 0.5f) * math::k_two_pi;
            const float down = (static_cast<float>(y) + 0.5f) / static_cast<float>(height) * math::k_pi;
            const math::Vec3 direction{std::sin(down) * std::sin(around), std::cos(down),
                                       -std::sin(down) * std::cos(around)};
            pixels.push_back((direction + math::Vec3{1.0f, 1.0f, 1.0f}) * 0.5f);
        }
    }
    return pixels;
}

} // namespace

TEST_CASE("Every direction of a panorama keeps its color") {
    const std::vector<math::Vec3> pixels = panorama_of_directions(256, 128);
    const detail::SkyCube cube = detail::to_cube({.width = 256, .height = 128, .pixels = pixels});
    REQUIRE(cube.size == 64);
    REQUIRE(cube.pixels.size() == 6 * 64 * 64);
    for (const gpu::CubeFace face : gpu::k_cube_faces) {
        const gpu::CubeFaceAxes axes = gpu::cube_face_axes(face);
        const math::Vec3 color = center_of(cube, face);
        CHECK(color.x == doctest::Approx((axes.forward[0] + 1.0f) * 0.5f).epsilon(0.02));
        CHECK(color.y == doctest::Approx((axes.forward[1] + 1.0f) * 0.5f).epsilon(0.02));
        CHECK(color.z == doctest::Approx((axes.forward[2] + 1.0f) * 0.5f).epsilon(0.02));
    }
}

TEST_CASE("The smallest panorama is one pixel") {
    const math::Vec3 pixel{0.5f, 2.0f, 8.0f};
    const detail::SkyCube cube = detail::to_cube({.width = 1, .height = 1, .pixels = {&pixel, 1}});
    CHECK(center_of(cube, gpu::CubeFace::Up).y == 2.0f);
    CHECK(center_of(cube, gpu::CubeFace::Backward).z == 8.0f);
}

TEST_CASE("Half floats keep light of any strength") {
    for (const float value : {1.0f, 0.5f, 0.333f, 100.25f, 65504.0f, 6.2e-5f, 1.0e-6f}) {
        CHECK(from_half(detail::to_half(value)) == doctest::Approx(value).epsilon(value < 1.0e-5f ? 0.06 : 0.001));
    }
    CHECK(detail::to_half(0.0f) == 0);
    CHECK(detail::to_half(-1.0f) == 0);
    CHECK(detail::to_half(std::numeric_limits<float>::quiet_NaN()) == 0);
    CHECK(from_half(detail::to_half(1.0e9f)) == 65504.0f);
    CHECK(from_half(detail::to_half(std::numeric_limits<float>::infinity())) == 65504.0f);
}
