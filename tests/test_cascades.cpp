// How shadow maps are laid over what a camera sees: coverage, overlap and stability.

#include "cascades.hpp"

#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace math = bytee::math;
namespace render = bytee::render;
namespace detail = bytee::render::detail;
using detail::Cascade;
using detail::CascadeSettings;

namespace {

struct Eye {
    render::Camera camera;
    float aspect = 1.0f;
};

std::vector<Eye> eyes() {
    std::vector<Eye> result;
    for (const math::Vec3 forward :
         {math::Vec3{0, 0, -1}, math::Vec3{1, 0, 0}, math::Vec3{0.5f, -0.7f, 0.3f}, math::Vec3{-0.2f, 0.9f, 0.4f}}) {
        const math::Vec3 position{12.3f, 1.7f, -45.6f};
        render::Camera camera = render::camera_looking_at(position, position + forward);
        camera.vertical_fov = 1.15f;
        for (const float aspect : {0.5f, 1.0f, 2.4f}) {
            result.push_back({.camera = camera, .aspect = aspect});
        }
    }
    return result;
}

const std::array k_suns{math::normalize(math::Vec3{0.4f, 1.0f, 0.3f}), math::normalize(math::Vec3{-1.0f, 0.1f, 0.2f}),
                        math::Vec3{0.0f, 1.0f, 0.0f}};

// The corners of what the camera sees at `distance`.
std::array<math::Vec3, 4> view_corners(const Eye& eye, float distance) {
    const float half_height = std::tan(eye.camera.vertical_fov * 0.5f) * distance;
    std::array<math::Vec3, 4> corners;
    for (std::size_t i = 0; i < corners.size(); ++i) {
        const float x = (i & 1u) != 0 ? 1.0f : -1.0f;
        const float y = (i & 2u) != 0 ? 1.0f : -1.0f;
        corners[i] = eye.camera.position +
                     eye.camera.rotation * math::Vec3{x * half_height * eye.aspect, y * half_height, -distance};
    }
    return corners;
}

} // namespace

TEST_CASE("Every cascade covers its slice, with room for the filter") {
    const CascadeSettings settings;
    const float limit = 1.0f - 2.0f * 3.0f / static_cast<float>(settings.resolution); // three texels from the edge
    for (const Eye& eye : eyes()) {
        for (const math::Vec3 sun : k_suns) {
            float begin = eye.camera.z_near;
            for (const Cascade& cascade : detail::fit_cascades(eye.camera, eye.aspect, sun, settings)) {
                for (const float distance : {begin, cascade.end}) {
                    for (const math::Vec3 corner : view_corners(eye, distance)) {
                        const math::Vec3 p = math::transform_point(cascade.world_to_shadow, corner);
                        CHECK(std::abs(p.x) <= limit);
                        CHECK(std::abs(p.y) <= limit);
                        CHECK(p.z >= 0.0f);
                        CHECK(p.z <= 1.0f);
                    }
                }
                begin = cascade.blend_start; // the next cascade must cover the fade too
            }
        }
    }
}

TEST_CASE("Cascades follow each other up to the shadow distance, coarser with distance") {
    const auto cascades = detail::fit_cascades({}, 1.5f, k_suns[0], {.distance = 120.0f});
    CHECK(cascades.back().end == doctest::Approx(120.0f));
    for (std::size_t i = 0; i < cascades.size(); ++i) {
        CHECK(cascades[i].blend_start < cascades[i].end);
        if (i > 0) {
            CHECK(cascades[i].blend_start > cascades[i - 1].end);
            CHECK(cascades[i].texel_size > cascades[i - 1].texel_size);
        }
    }
}

TEST_CASE("Casters are what lies between a slice and the sun") {
    for (const Eye& eye : eyes()) {
        for (const math::Vec3 sun : k_suns) {
            for (const Cascade& cascade : detail::fit_cascades(eye.camera, eye.aspect, sun, {})) {
                const math::Vec3 lit =
                    eye.camera.position + eye.camera.rotation * math::Vec3{0.0f, 0.0f, -cascade.end}; // in the slice
                const float size = cascade.texel_size;
                const float map_size = size * 2048.0f;
                const auto casts = [&](math::Vec3 center, float radius) {
                    return detail::test_sphere(cascade.casters, {.center = center, .radius = radius}).visible();
                };
                CHECK(casts(lit, size));
                CHECK(casts(lit + sun * 1000.0f, size));               // however near to the sun
                CHECK_FALSE(casts(lit - sun * map_size * 1.1f, size)); // behind everything lit
                const math::Vec3 aside = math::normalize(math::cross(sun, math::Vec3{0.3f, 0.2f, 0.9f}));
                CHECK_FALSE(casts(lit + aside * map_size * 1.5f, size));
                CHECK(casts(lit + aside * map_size * 1.5f, map_size * 2.0f)); // large enough to reach in
                CHECK_FALSE(casts(lit, size * 0.4f)); // its shadow would be smaller than a texel
            }
        }
    }
}

TEST_CASE("Depth grows towards the sun") {
    for (const Cascade& cascade : detail::fit_cascades({}, 1.0f, k_suns[0], {})) {
        const math::Vec3 p{1.0f, 2.0f, -3.0f};
        CHECK(math::transform_point(cascade.world_to_shadow, p + k_suns[0]).z >
              math::transform_point(cascade.world_to_shadow, p).z);
    }
}

TEST_CASE("Shadow maps move in whole texels while the camera moves and turns") {
    const CascadeSettings settings;
    const math::Vec3 fixed{3.0f, 0.5f, -7.0f}; // a point in the world
    for (const math::Vec3 sun : k_suns) {
        const auto reference = detail::fit_cascades({}, 1.0f, sun, settings);
        for (int step = 1; step <= 50; ++step) {
            const float t = static_cast<float>(step);
            const math::Vec3 position{0.037f * t, 0.011f * t, -0.053f * t};
            const render::Camera camera = render::camera_looking_at(
                position, position + math::Vec3{std::sin(0.02f * t), 0.1f, -std::cos(0.02f * t)});
            const auto moved = detail::fit_cascades(camera, 1.0f, sun, settings);
            for (std::size_t i = 0; i < moved.size(); ++i) {
                CHECK(moved[i].texel_size == reference[i].texel_size);
                const math::Vec3 before = math::transform_point(reference[i].world_to_shadow, fixed);
                const math::Vec3 after = math::transform_point(moved[i].world_to_shadow, fixed);
                const float half = static_cast<float>(settings.resolution) * 0.5f;
                for (const float texels : {(after.x - before.x) * half, (after.y - before.y) * half}) {
                    CHECK(std::abs(texels - std::round(texels)) < 0.02f); // float rounding
                }
            }
        }
    }
}
