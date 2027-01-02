// Shadows of point and spot lights.

#include "render_fixture.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;
using bytee::render::tests::RenderFixture;
using bytee::tests::Rgba8Image;

namespace {

// A white wall 8 units wide that fills the picture, in the dark, and a small box 1 in front of it. The light is 2 in
// front of it: what the box hides is twice as large as the box.
struct LightShadowsFixture : RenderFixture {
    render::MeshId wall = must(assets.add_mesh(render::make_box({20.0f, 20.0f, 0.5f})));
    render::MeshId box = must(assets.add_mesh(render::make_box({0.25f, 0.25f, 0.05f})));
    render::MaterialId white = must(assets.add_material({.base_color = {1.0f, 1.0f, 1.0f}, .roughness = 1.0f}));
    render::Camera camera{.position = {0.0f, 0.0f, 10.0f}, .vertical_fov = 2.0f * std::atan(0.4f)};
    render::PointLight point{.position = {0.0f, 0.0f, 2.0f}, .intensity = 3.0f, .range = 30.0f, .casts_shadows = true};
    render::SpotLight spot{.position = {0.0f, 0.0f, 2.0f},
                           .direction = {0.0f, 0.0f, -1.0f},
                           .intensity = 3.0f,
                           .range = 30.0f,
                           .inner_angle = 0.9f,
                           .outer_angle = 1.0f,
                           .casts_shadows = true};

    LightShadowsFixture() { begin_frame(); }
    void begin_frame() {
        clear_frame();
        frame.add({.mesh = wall, .material = white, .transform = {.translation = {0.0f, 0.0f, -0.5f}}});
    }
    // Where its shadow is not hidden behind it.
    void add_box() { frame.add({.mesh = box, .material = white, .transform = {.translation = {1.0f, 0.0f, 1.0f}}}); }

    static int shade_at(const Rgba8Image& image, float x, float y) {
        return image.at(static_cast<std::uint32_t>(32.0f + x * 8.0f), static_cast<std::uint32_t>(32.0f - y * 8.0f)).g;
    }
    static void check_shadow(const Rgba8Image& image) {
        CHECK(shade_at(image, 2.1f, 0.0f) == 0); // from 1.5 to 2.5
        CHECK(shade_at(image, 2.1f, 0.3f) == 0);
        CHECK(shade_at(image, 2.1f, 0.8f) > 80);
        CHECK(shade_at(image, 2.8f, 0.0f) > 50);
        CHECK(shade_at(image, -2.1f, 0.0f) > 80);
    }
};

} // namespace

TEST_CASE_FIXTURE(LightShadowsFixture, "Lights cast shadows if they are asked to") {
    add_box();
    SUBCASE("a point light") {
        frame.add_light(point);
        check_shadow(draw(camera));
        CHECK(renderer.report().light_shadows.maps == 6);
    }
    SUBCASE("a spot light") {
        frame.add_light(spot);
        check_shadow(draw(camera));
        CHECK(renderer.report().light_shadows.maps == 1);
        CHECK(renderer.report().light_shadows.draw_calls == 2);
    }
    SUBCASE("a very wide spot light") {
        spot.outer_angle = 1.5f;
        frame.add_light(spot);
        check_shadow(draw(camera));
        CHECK(renderer.report().light_shadows.maps == 6);
    }
    SUBCASE("and not otherwise") {
        point.casts_shadows = false;
        frame.add_light(point);
        CHECK(shade_at(draw(camera), 2.1f, 0.0f) > 80);
        CHECK(renderer.report().light_shadows.maps == 0);
    }
    CHECK(renderer.report().problems.empty());
}

TEST_CASE_FIXTURE(LightShadowsFixture, "Lights without shadows look the same beside others that have some") {
    frame.add_light(point);
    add_box();
    spot.casts_shadows = false;
    frame.add_light(spot);
    const Rgba8Image image = draw(camera);
    CHECK(shade_at(image, 2.1f, 0.0f) > 50);                           // the spot light alone
    CHECK(shade_at(image, 2.1f, 0.0f) < shade_at(image, -2.1f, 0.0f)); // both
}

TEST_CASE_FIXTURE(LightShadowsFixture, "What is nearer than shadow_start throws no shadow") {
    frame.add({.mesh = box, .material = white, .transform = {.translation = {0.0f, 0.0f, 1.8f}}});
    frame.add_light(point);
    CHECK(shade_at(draw(camera), 1.5f, 0.0f) == 0);
    begin_frame();
    frame.add({.mesh = box, .material = white, .transform = {.translation = {0.0f, 0.0f, 1.8f}}});
    point.shadow_start = 0.4f;
    frame.add_light(point);
    CHECK(shade_at(draw(camera), 1.5f, 0.0f) > 80);
}

TEST_CASE_FIXTURE(LightShadowsFixture, "An evenly lit wall does not shadow itself, and the maps have no seams") {
    frame.add_light(point);
    const Rgba8Image with = draw(camera);
    begin_frame();
    point.casts_shadows = false;
    frame.add_light(point);
    const Rgba8Image without = draw(camera);
    for (std::uint32_t y = 0; y < with.height; ++y) {
        for (std::uint32_t x = 0; x < with.width; ++x) {
            CHECK(std::abs(with.at(x, y).g - without.at(x, y).g) <= 1);
        }
    }
}

TEST_CASE_FIXTURE(LightShadowsFixture, "All views share the maps") {
    add_box();
    frame.add_light(spot);
    render::Camera beside = camera;
    beside.position.x = 1.0f;
    const auto images = draw(std::array{camera, beside});
    check_shadow(images[0]);
    CHECK(shade_at(images[1], 1.1f, 0.0f) == 0);
    CHECK(renderer.report().light_shadows.maps == 1);
}

TEST_CASE_FIXTURE(LightShadowsFixture, "Static objects throw shadows, too") {
    frame.add(must(assets.add_static_group(
        std::array{render::Object{.mesh = box, .material = white, .transform = {.translation = {1.0f, 0.0f, 1.0f}}}})));
    frame.add_light(point);
    check_shadow(draw(camera));
}

TEST_CASE_FIXTURE(LightShadowsFixture, "Lights beyond the limit shine without shadows, and the report says so") {
    add_box();
    for (int i = 0; i < 5; ++i) { // room for four
        frame.add_light(point);
    }
    const Rgba8Image image = draw(camera);
    CHECK(shade_at(image, 2.1f, 0.0f) > 80); // of the fifth
    REQUIRE(renderer.report().problems.size() == 1);
    CHECK(renderer.report().problems[0].kind == render::ProblemKind::TooManyLightShadows);
    CHECK(renderer.report().problems[0].count == 1);
}

TEST_CASE_FIXTURE(RenderFixture, "Impossible numbers and sizes of light shadow maps are refused") {
    for (const render::RendererDesc& desc :
         {render::RendererDesc{.max_light_shadow_maps = 65}, render::RendererDesc{.light_shadow_resolution = 63},
          render::RendererDesc{.light_shadow_resolution = 8193}}) {
        const auto created = render::create_renderer(device, desc);
        REQUIRE_FALSE(created.has_value());
        CHECK(created.error().code() == core::ErrorCode::InvalidArgument);
    }
}
