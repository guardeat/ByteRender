// Corners get less of the light from around, and nothing else changes.

#include "render_fixture.hpp"

#include <bytee/math/scalar.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace math = bytee::math;
namespace render = bytee::render;
using bytee::render::tests::is_near;
using bytee::render::tests::RenderFixture;
using bytee::render::tests::Rgba8;
using bytee::render::tests::Rgba8Image;

namespace {

// A white floor that meets a white wall in the middle of the picture, under an even sky.
struct OcclusionFixture : RenderFixture {
    render::MeshId plate = must(assets.add_mesh(render::make_box({50.0f, 1.0f, 50.0f})));
    render::MaterialId white = must(assets.add_material({.base_color = {0.9f, 0.9f, 0.9f}, .roughness = 1.0f}));
    render::Camera camera = render::camera_looking_at({0.0f, 3.0f, 3.0f}, {});

    OcclusionFixture() {
        clear_frame();
        frame.background = {0.6f, 0.6f, 0.6f};
        add_floor();
    }
    void add_floor() {
        frame.add({.mesh = plate, .material = white, .transform = {.translation = {0.0f, -1.0f, 0.0f}}});
    }
    void add_wall() {
        frame.add({.mesh = plate,
                   .material = white,
                   .transform = {.translation = {0.0f, 0.0f, -1.0f},
                                 .rotation = math::from_axis_angle(math::axis::x, math::k_half_pi)}});
    }
    [[nodiscard]] Rgba8Image draw_with(float occlusion) {
        camera.ambient_occlusion = occlusion;
        return draw(camera);
    }
};

} // namespace

TEST_CASE_FIXTURE(OcclusionFixture, "Corners are darker, and the more the nearer") {
    add_wall();
    const Rgba8Image without = draw_with(0.0f);
    const Rgba8Image with = draw_with(1.0f);
    const auto lost = [&](std::uint32_t y) { return without.at(32, y).g - with.at(32, y).g; };
    CHECK(lost(33) > 10);
    CHECK(lost(30) > 10);
    CHECK(lost(33) > lost(37) + 5);
    CHECK(lost(30) > lost(26) + 5);
    CHECK(std::abs(lost(60)) <= 1); // farther than the radius
    CHECK(std::abs(lost(3)) <= 1);

    const int half = without.at(32, 33).g - draw_with(0.5f).at(32, 33).g;
    CHECK(half > lost(33) / 4);
    CHECK(half < lost(33) * 3 / 4);
}

TEST_CASE_FIXTURE(OcclusionFixture, "The radius says how far it reaches") {
    add_wall();
    const Rgba8Image without = draw_with(0.0f);
    camera.occlusion_radius = 0.3f;
    CHECK(std::abs(draw_with(1.0f).at(32, 40).g - without.at(32, 40).g) <= 1);
    camera.occlusion_radius = 3.0f;
    CHECK(without.at(32, 40).g - draw_with(1.0f).at(32, 40).g > 4);
}

TEST_CASE_FIXTURE(OcclusionFixture, "Open surfaces stay as they are, from every side") {
    for (const float height : {0.4f, 2.0f, 20.0f}) {
        for (const float roll : {0.0f, 0.7f}) {
            camera = render::camera_looking_at({0.0f, height, 3.0f}, {});
            camera.rotation = camera.rotation * math::from_axis_angle(math::axis::z, roll);
            const Rgba8Image without = draw_with(0.0f);
            const Rgba8Image with = draw_with(1.0f);
            for (std::uint32_t y = 0; y < with.height; ++y) {
                for (std::uint32_t x = 0; x < with.width; ++x) {
                    CHECK(is_near(with.at(x, y), without.at(x, y), 2));
                }
            }
        }
    }
}

TEST_CASE_FIXTURE(OcclusionFixture, "The light of the sun, of lamps and of what glows is not touched") {
    frame.background = {}; // no light from around
    add_wall();
    frame.sun = render::Sun{.direction = {-0.3f, -1.0f, -1.0f}, .intensity = 0.4f, .shadow_distance = 0.0f};
    frame.add_light(render::PointLight{.position = {0.5f, 1.0f, 1.0f}, .intensity = 0.3f});
    frame.add({.mesh = must(assets.add_mesh(render::make_box({0.2f, 0.2f, 0.2f}))),
               .material = must(assets.add_material({.base_color = {}, .emissive = {0.1f, 0.5f, 0.2f}}))});
    const Rgba8Image without = draw_with(0.0f);
    const Rgba8Image with = draw_with(1.0f);
    CHECK(without.at(32, 34).g > 40);
    CHECK(std::ranges::equal(with.pixels, without.pixels, [](Rgba8 a, Rgba8 b) { return is_near(a, b, 2); }));
}

TEST_CASE_FIXTURE(OcclusionFixture, "Things do not darken what is far behind them") {
    frame.clear();
    frame.background = {0.6f, 0.6f, 0.6f};
    add_wall();
    camera = {.position = {0.0f, 0.0f, 10.0f}};
    const auto add_sign = [this](float z) { // black, so nothing of it is mistaken for the wall
        frame.add({.mesh = must(assets.add_mesh(render::make_box({1.0f, 1.0f, 0.02f}))),
                   .material = must(assets.add_material({.base_color = {}, .roughness = 1.0f})),
                   .transform = {.translation = {0.0f, 0.0f, z}}});
    };
    add_sign(6.0f);
    const Rgba8Image without = draw_with(0.0f);
    const Rgba8Image with = draw_with(1.0f);
    const auto beside = [](const Rgba8Image& image) { // the first pixel that shows the wall alone
        std::uint32_t x = 33;
        while (image.at(x, 32).g < 150) {
            ++x;
        }
        return x + 1;
    };
    const std::uint32_t x = beside(without);
    CHECK(x < 60);
    CHECK(is_near(with.at(x, 32), without.at(x, 32), 3));
}
