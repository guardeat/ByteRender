// Shadows of the sun.

#include "render_fixture.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;
using bytee::render::tests::RenderFixture;
using bytee::render::tests::Rgba8Image;

namespace {

// A white floor seen from straight above, 16 units wide: x of the world goes right, z down. The sun shines from the
// left, at 45 degrees: what is n above the floor has its shadow n to the right.
struct ShadowFixture : RenderFixture {
    render::MeshId floor = must(assets.add_mesh(render::make_plane({100.0f, 100.0f})));
    render::MeshId box = must(assets.add_mesh(render::make_box({1.0f, 1.0f, 1.0f})));
    render::MaterialId white = must(assets.add_material({.base_color = {0.7f, 0.7f, 0.7f}, .roughness = 1.0f}));
    render::Camera from_above{.position = {0.0f, 20.0f, 0.0f},
                              .rotation = math::from_axis_angle(math::axis::x, -math::k_half_pi),
                              .vertical_fov = 2.0f * std::atan(8.0f / 20.0f)};

    ShadowFixture() { begin_frame(); }
    void begin_frame() {
        frame.clear();
        frame.background = {};
        frame.sun = render::Sun{.direction = {1.0f, -1.0f, 0.0f}, .intensity = 1.4f};
        frame.add({.mesh = floor, .material = white});
    }
    static int shade_at(const Rgba8Image& image, float x, float z) {
        return image.at(static_cast<std::uint32_t>(32.0f + x * 4.0f), static_cast<std::uint32_t>(32.0f + z * 4.0f)).g;
    }
    static bool is_shadow(int shade) { return shade < 10; }
    static bool is_lit(int shade) { return shade > 200; }
};

} // namespace

TEST_CASE_FIXTURE(ShadowFixture, "Objects throw shadows away from the sun") {
    frame.add({.mesh = box, .material = white, .transform = {.translation = {-2.0f, 4.0f, 0.0f}}});
    const Rgba8Image image = draw(from_above);
    CHECK(is_shadow(shade_at(image, 2.0f, 0.0f)));
    CHECK(is_shadow(shade_at(image, 2.8f, 0.7f)));
    CHECK(is_lit(shade_at(image, 2.0f, 1.8f)));
    CHECK(is_lit(shade_at(image, 5.0f, 0.0f)));
    CHECK(is_lit(shade_at(image, -6.0f, 0.0f)));
    CHECK(renderer.report().views[0].shadow_draw_calls > 0);

    SUBCASE("unless there is no sun") {
        frame.sun.reset();
        static_cast<void>(draw(from_above));
        CHECK(renderer.report().views[0].shadow_draw_calls == 0);
    }
    SUBCASE("unless its shadows are turned off") {
        frame.sun->shadow_distance = 0.0f;
        CHECK(is_lit(shade_at(draw(from_above), 2.0f, 0.0f)));
        CHECK(renderer.report().views[0].shadow_draw_calls == 0);
    }
    SUBCASE("unless they are too far away") {
        frame.sun->shadow_distance = 15.0f;
        CHECK(is_lit(shade_at(draw(from_above), 2.0f, 0.0f)));
    }
}

TEST_CASE_FIXTURE(ShadowFixture, "What is outside the picture throws shadows into it") {
    frame.add({.mesh = box, .material = white, .transform = {.translation = {-30.0f, 30.0f, 0.0f}}});
    const Rgba8Image image = draw(from_above);
    CHECK(renderer.report().views[0].objects == 1);
    CHECK(is_shadow(shade_at(image, 0.0f, 0.0f)));
    CHECK(is_lit(shade_at(image, 3.0f, 0.0f)));
}

TEST_CASE_FIXTURE(ShadowFixture, "Every kind of object throws shadows") {
    const math::Transform place{.translation = {-2.0f, 4.0f, 0.0f}};
    SUBCASE("static") {
        frame.add(must(assets.add_static_group(std::array{render::Object{.mesh = box, .transform = place}})));
    }
    SUBCASE("mirrored") {
        frame.add({.mesh = box, .transform = {.translation = place.translation, .scale = {-1.0f, 1.0f, 1.0f}}});
    }
    SUBCASE("posed") {
        render::MeshData mesh = render::make_box({1.0f, 1.0f, 1.0f});
        mesh.skin.assign(mesh.vertices.size(), {.weights = {1.0f, 0.0f, 0.0f, 0.0f}});
        const std::array pose{math::to_mat4(place)};
        frame.add({.mesh = must(assets.add_mesh(mesh))}, pose);
    }
    CHECK(is_shadow(shade_at(draw(from_above), 2.0f, 0.0f)));
}

TEST_CASE_FIXTURE(ShadowFixture, "Lit surfaces do not shadow themselves") {
    for (const math::Vec3 direction : {math::Vec3{1.0f, -1.0f, 0.0f}, math::Vec3{1.0f, -0.12f, 0.4f}}) {
        for (const float height : {3.0f, 20.0f, 60.0f}) { // through every cascade
            begin_frame();
            frame.sun->direction = direction;
            frame.sun->intensity = 0.5f / math::normalize(-direction).y;
            from_above.position.y = height;
            const Rgba8Image image = draw(from_above);
            const auto [darkest, brightest] =
                std::ranges::minmax(image.pixels, {}, [](bytee::tests::Rgba8 pixel) { return pixel.g; });
            CHECK(brightest.g > 100);
            CHECK(brightest.g - darkest.g <= 3);
        }
    }
}

TEST_CASE_FIXTURE(ShadowFixture, "Several views have shadows of their own") {
    frame.add({.mesh = box, .material = white, .transform = {.translation = {-2.0f, 4.0f, 0.0f}}});
    render::Camera beside = from_above;
    beside.position.x = 4.0f;
    const auto images = draw(std::array{from_above, beside});
    CHECK(is_shadow(shade_at(images[0], 2.0f, 0.0f)));
    CHECK(is_shadow(shade_at(images[1], -2.0f, 0.0f)));
    CHECK(is_lit(shade_at(images[1], 2.0f, 0.0f)));
}

TEST_CASE_FIXTURE(RenderFixture, "Impossible shadow resolutions are refused") {
    for (const std::uint32_t resolution : {0u, 63u, 8193u}) {
        const auto created = render::create_renderer(device, {.shadow_resolution = resolution});
        REQUIRE_FALSE(created.has_value());
        CHECK(created.error().code() == core::ErrorCode::InvalidArgument);
    }
}
