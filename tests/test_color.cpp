#include <bytee/render/color.hpp>

#include <doctest/doctest.h>

namespace math = bytee::math;
namespace render = bytee::render;

TEST_CASE("srgb converts written colors to linear") {
    CHECK(render::srgb(0x000000) == math::Vec3{0.0f, 0.0f, 0.0f});
    CHECK(render::srgb(0xFFFFFF) == math::Vec3{1.0f, 1.0f, 1.0f});

    // Middle grey is much darker in linear light, and the lowest values follow the curve's straight part.
    CHECK(render::srgb(0x808080).x == doctest::Approx(0.21586f).epsilon(0.001));
    CHECK(render::srgb(0x0A0A0A).x == doctest::Approx(0.0030353f).epsilon(0.001));
}

TEST_CASE("srgb reads 0xRRGGBB") {
    CHECK(render::srgb(0xFF0000) == math::Vec3{1.0f, 0.0f, 0.0f});
    CHECK(render::srgb(0x00FF00) == math::Vec3{0.0f, 1.0f, 0.0f});
    CHECK(render::srgb(0x0000FF) == math::Vec3{0.0f, 0.0f, 1.0f});
}
