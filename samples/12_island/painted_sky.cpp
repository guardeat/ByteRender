#include "painted_sky.hpp"

#include <bytee/math/scalar.hpp>
#include <bytee/render/color.hpp>

#include <cmath>

namespace math = bytee::math;
namespace render = bytee::render;

namespace {

float random_at(float x, float y) noexcept {
    const float value = std::sin(x * 127.1f + y * 311.7f) * 43758.547f;
    return value - std::floor(value);
}

// From 0 to 1, smooth, a new value every unit.
float noise_at(math::Vec2 place) noexcept {
    const float x = std::floor(place.x);
    const float y = std::floor(place.y);
    const float blend_x = math::smoothstep(0.0f, 1.0f, place.x - x);
    const float blend_y = math::smoothstep(0.0f, 1.0f, place.y - y);
    return math::lerp(math::lerp(random_at(x, y), random_at(x + 1.0f, y), blend_x),
                      math::lerp(random_at(x, y + 1.0f), random_at(x + 1.0f, y + 1.0f), blend_x), blend_y);
}

// How thick the clouds are; below 0 there is none. Large shapes with round edges.
float cloud_at(math::Vec2 place) noexcept {
    float sum = 0.0f;
    float part = 0.5f;
    for (int i = 0; i < 6; ++i) {
        sum += part * noise_at(place);
        place = math::Vec2{0.8f * place.x - 0.6f * place.y, 0.6f * place.x + 0.8f * place.y} * 2.05f;
        part *= 0.5f;
    }
    return (sum - 0.53f) * 5.0f;
}

math::Vec3 sky_color(math::Vec3 direction, math::Vec3 to_sun) noexcept {
    const float up = math::max(direction.y, 0.0f);
    const math::Vec3 blue = math::lerp(render::srgb(0xBFE6F5), render::srgb(0x2F7FD6), std::pow(up, 0.55f));
    const float towards_sun = math::max(math::dot(direction, to_sun), 0.0f);
    math::Vec3 color = blue + math::Vec3{1.0f, 0.85f, 0.6f} * (0.35f * std::pow(towards_sun, 24.0f) +
                                                               6.0f * math::smoothstep(0.9993f, 0.9997f, towards_sun));
    if (direction.y <= 0.0f) {
        return color;
    }
    const math::Vec2 place = math::Vec2{direction.x, direction.z} * (1.5f / (direction.y + 0.14f));
    const float cloud = math::saturate(cloud_at(place));
    // Less cloud towards the sun: that side is lit.
    const math::Vec2 lit_side = place + math::Vec2{to_sun.x, to_sun.z} * 0.22f;
    const float light = math::saturate(0.6f + 0.45f * (cloud_at(place) - cloud_at(lit_side)));
    const math::Vec3 cloud_color = math::lerp(render::srgb(0xB4C6DE), math::Vec3{1.25f, 1.2f, 1.12f}, light);
    const float there = math::smoothstep(0.0f, 0.5f, cloud) * math::smoothstep(0.01f, 0.14f, direction.y);
    return math::lerp(color, cloud_color, there * 0.95f);
}

} // namespace

PaintedSky paint_sky(math::Vec3 to_sun) {
    PaintedSky sky{.width = 2048, .height = 1024, .pixels = {}};
    sky.pixels.reserve(std::size_t{sky.width} * sky.height);
    for (std::uint32_t y = 0; y < sky.height; ++y) {
        const float up = (0.5f - (static_cast<float>(y) + 0.5f) / static_cast<float>(sky.height)) * math::k_pi;
        for (std::uint32_t x = 0; x < sky.width; ++x) {
            const float around =
                ((static_cast<float>(x) + 0.5f) / static_cast<float>(sky.width) - 0.5f) * math::k_two_pi;
            sky.pixels.push_back(
                sky_color({std::sin(around) * std::cos(up), std::sin(up), -std::cos(around) * std::cos(up)}, to_sun));
        }
    }
    return sky;
}
