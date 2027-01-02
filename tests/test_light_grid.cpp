// Which lights reach which part of a picture, against asking every light.

#include "light_grid.hpp"

#include <bytee/math/scalar.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <random>

namespace math = bytee::math;
namespace render = bytee::render;
namespace detail = bytee::render::detail;

namespace {

constexpr float k_aspect = 1.6f;

detail::CullVolume volume_of(const render::Camera& camera) {
    return detail::camera_volume(camera, k_aspect, 720);
}

// Whether a pixel that shows `point` asks the light. `x`, `y`: place in the picture, 0 to 1, from the top left.
bool asks(const detail::LightGrid& lights, std::uint32_t light, float x, float y, float depth, float near_depth) {
    const auto column = static_cast<std::uint32_t>(x * static_cast<float>(detail::k_light_tiles_x));
    const auto row = static_cast<std::uint32_t>(y * static_cast<float>(detail::k_light_tiles_y));
    const auto& tile = lights.grid().tiles[row * detail::k_light_tiles_x + column];
    const auto slice = lights.grid().slices[detail::light_slice(depth, near_depth)];
    return (tile[light / 32] >> (light % 32) & 1u) != 0 && light >= slice.first && light <= slice.last;
}

} // namespace

TEST_CASE("Every pixel asks every light that reaches it, and few others") {
    std::mt19937 engine{7}; // NOLINT: the same numbers every time
    std::uniform_real_distribution<float> fraction{0.0f, 1.0f};
    const auto between = [&](float low, float high) { return low + (high - low) * fraction(engine); };
    std::uint64_t asked = 0;
    std::uint64_t reached = 0;
    for (int round = 0; round < 20; ++round) {
        render::Frame frame;
        for (int i = 0; i < 300; ++i) {
            const math::Vec3 position{between(-40.0f, 40.0f), between(-10.0f, 10.0f), between(-40.0f, 40.0f)};
            const float range = between(0.1f, 6.0f);
            if (i % 2 == 0) {
                frame.add_light(render::PointLight{.position = position, .range = range});
            } else {
                frame.add_light(render::SpotLight{.position = position, .range = range});
            }
        }
        const math::Vec3 eye{between(-10.0f, 10.0f), between(-3.0f, 3.0f), between(-10.0f, 10.0f)};
        const render::Camera camera =
            render::camera_looking_at(eye, eye + math::Vec3{between(-1.0f, 1.0f), between(-0.5f, 0.5f), 1.0f});
        detail::LightGrid lights;
        lights.build(frame, volume_of(camera), {});
        const float tangent = std::tan(camera.vertical_fov * 0.5f);
        for (int i = 0; i < 2000; ++i) {
            const float x = fraction(engine);
            const float y = fraction(engine);
            const float depth = camera.z_near * std::pow(500.0f, fraction(engine));
            const math::Vec3 point =
                eye +
                camera.rotation *
                    (math::Vec3{(x * 2.0f - 1.0f) * tangent * k_aspect, (1.0f - y * 2.0f) * tangent, -1.0f} * depth);
            std::uint32_t found = 0;
            for (std::uint32_t light = 0; light < lights.lights().size(); ++light) {
                const bool in_grid = asks(lights, light, x, y, depth, camera.z_near);
                asked += in_grid ? 1u : 0u;
                if (math::distance(lights.lights()[light].position, point) < lights.lights()[light].range) {
                    CHECK(in_grid);
                    ++found;
                }
            }
            reached += found;
            const auto reaches = [&](const auto& light) { return math::distance(light.position, point) < light.range; };
            const auto expected = std::ranges::count_if(frame.point_lights(), reaches) +
                                  std::ranges::count_if(frame.spot_lights(), reaches);
            CHECK(found == expected); // none was left out before the grid
        }
    }
    CHECK(reached > 1000);
    CHECK(asked < reached * 8);
}

TEST_CASE("Too many lights: the farthest are left out") {
    render::Frame frame;
    constexpr std::uint32_t k_count = detail::k_max_view_lights + 100;
    for (std::uint32_t i = 0; i < k_count; ++i) { // the nearest last
        frame.add_light(
            render::PointLight{.position = {0.0f, 0.0f, -5.0f - static_cast<float>(k_count - i)}, .range = 1.0f});
    }
    detail::LightGrid lights;
    lights.build(frame, volume_of({}), {});
    CHECK(lights.dropped() == 100);
    REQUIRE(lights.lights().size() == detail::k_max_view_lights);
    CHECK(lights.lights().front().position.z == -6.0f);
    CHECK(std::ranges::is_sorted(lights.lights(), std::ranges::greater{},
                                 [](const detail::GpuLight& light) { return light.position.z; }));

    frame.clear();
    lights.build(frame, volume_of({}), {});
    CHECK(lights.dropped() == 0);
    CHECK(lights.lights().empty());
}

TEST_CASE("Lights that light nothing are left out") {
    render::Frame frame;
    const math::Vec3 ahead{0.0f, 0.0f, -5.0f};
    frame.add_light(render::PointLight{.position = ahead, .range = 0.0f});
    frame.add_light(render::PointLight{.position = ahead, .intensity = 0.0f});
    frame.add_light(render::PointLight{.position = {std::nanf(""), 0.0f, -5.0f}});
    frame.add_light(render::PointLight{.position = {0.0f, 0.0f, 20.0f}});
    detail::LightGrid lights;
    lights.build(frame, volume_of({}), {});
    CHECK(lights.lights().empty());
}
