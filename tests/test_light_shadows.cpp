// Which lights get shadow maps, and what those see.

#include "light_shadows.hpp"

#include <bytee/math/scalar.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <random>

namespace math = bytee::math;
namespace render = bytee::render;
namespace detail = bytee::render::detail;

namespace {

const std::array k_camera{detail::camera_volume({}, 1.6f, 720)}; // at the origin, looks along -z

detail::LightShadows find(const render::Frame& frame, std::uint32_t max_maps = 24) {
    detail::LightShadows shadows;
    shadows.find(frame, k_camera, {.max_maps = max_maps, .resolution = 512});
    return shadows;
}

render::PointLight point_at(float z) {
    return {.position = {0.0f, 0.0f, z}, .range = 3.0f, .casts_shadows = true};
}

} // namespace

TEST_CASE("Only lights that are asked to cast shadows, and are seen, get maps") {
    render::Frame frame;
    frame.add_light(render::PointLight{.position = {0.0f, 0.0f, -5.0f}});
    frame.add_light(point_at(-5.0f));
    frame.add_light(point_at(50.0f)); // behind the camera
    frame.add_light(render::SpotLight{.position = {0.0f, 0.0f, -6.0f}, .casts_shadows = true});
    const detail::LightShadows shadows = find(frame);
    CHECK(shadows.maps().size() == 7);
    CHECK(shadows.maps_of(0).count == 0);
    CHECK(shadows.maps_of(1).count == 6);
    CHECK(shadows.maps_of(2).count == 0);
    CHECK(shadows.maps_of(3).count == 1);
    CHECK(shadows.maps_of(3).first == 6);
    CHECK(shadows.left_out() == 0);
}

TEST_CASE("The nearest lights get maps first, and what is left goes to those that need less") {
    render::Frame frame;
    frame.add_light(point_at(-20.0f));
    frame.add_light(point_at(-5.0f));
    frame.add_light(render::SpotLight{.position = {0.0f, 0.0f, -30.0f}, .casts_shadows = true});
    const detail::LightShadows shadows = find(frame, 8);
    CHECK(shadows.maps_of(0).count == 0);
    CHECK(shadows.maps_of(1).count == 6);
    CHECK(shadows.maps_of(2).count == 1);
    CHECK(shadows.left_out() == 1);
    CHECK(find(frame, 0).maps().empty());
}

TEST_CASE("Wide spot lights look everywhere, like point lights") {
    render::Frame frame;
    frame.add_light(render::SpotLight{.position = {0.0f, 0.0f, -5.0f}, .outer_angle = 1.5f, .casts_shadows = true});
    CHECK(find(frame).maps().size() == 6);
}

TEST_CASE("Around a point light every place is in the map of its direction, and everything in range throws shadows") {
    render::Frame frame;
    frame.add_light(point_at(-5.0f));
    const detail::LightShadows shadows = find(frame);
    REQUIRE(shadows.maps().size() == 6);
    std::mt19937 engine{5}; // NOLINT: the same numbers every time
    std::uniform_real_distribution<float> fraction{-1.0f, 1.0f};
    for (int i = 0; i < 1000; ++i) {
        const math::Vec3 direction = math::normalize(math::Vec3{fraction(engine), fraction(engine), fraction(engine)});
        const float distance = 1.55f + 1.4f * fraction(engine); // 0.15 to 2.95
        const math::Vec3 place = math::Vec3{0.0f, 0.0f, -5.0f} + direction * distance;
        const math::Vec3 size{math::abs(direction.x), math::abs(direction.y), math::abs(direction.z)};
        std::size_t map = direction.z > 0.0f ? 4u : 5u; // as shaders/light_shadow.glsl chooses it
        if (size.x >= size.y && size.x >= size.z) {
            map = direction.x > 0.0f ? 0u : 1u;
        } else if (size.y >= size.z) {
            map = direction.y > 0.0f ? 2u : 3u;
        }
        const detail::LightShadowMap& seen = shadows.maps()[map];
        const math::Vec4 clip = seen.world_to_shadow * math::Vec4{place.x, place.y, place.z, 1.0f};
        CHECK(clip.w > 0.0f);
        CHECK(math::abs(clip.x) <= clip.w);
        CHECK(math::abs(clip.y) <= clip.w);
        CHECK(clip.z / clip.w == doctest::Approx(0.1f / clip.w)); // from 1 at shadow_start towards 0
        CHECK(detail::test_sphere(seen.casters, {.center = place, .radius = 0.05f}).visible());
    }
    for (const detail::LightShadowMap& map : shadows.maps()) {
        CHECK_FALSE(detail::test_sphere(map.casters, {.center = {0.0f, 0.0f, -10.0f}, .radius = 1.0f}).visible());
    }
}
