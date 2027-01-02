// Materials with a function of the program's own (tests/shaders/paint.glsl, halves.glsl).

#include "halves.surface.hpp"
#include "paint.surface.hpp"
#include "render_fixture.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>

namespace core = bytee::core;
namespace gpu = bytee::gpu;
namespace math = bytee::math;
namespace render = bytee::render;
namespace surfaces = bytee::render::tests::surfaces;
using bytee::render::tests::center;
using bytee::render::tests::is_near;
using bytee::render::tests::RenderFixture;
using bytee::render::tests::Rgba8;
using bytee::render::tests::Rgba8Image;

namespace {

constexpr std::array k_surfaces{surfaces::paint, surfaces::halves};

struct SurfacesFixture : RenderFixture {
    const render::Camera camera{.position = {0.0f, 0.0f, 3.0f}};
    render::MeshId square;

    SurfacesFixture() {
        renderer = make_renderer(device, 4, k_surfaces);
        square = must(assets.add_mesh(render::make_box({1.0f, 1.0f, 0.1f})));
        frame.background = {};
    }
    // What is in the middle of a picture with one square of that material.
    Rgba8 look_of(const render::MaterialDesc& material) {
        frame.add({.mesh = square, .material = must(assets.add_material(material))});
        const Rgba8 color = center(draw(camera));
        clear_frame();
        return color;
    }
};

} // namespace

TEST_CASE_FIXTURE(SurfacesFixture, "A surface decides what a material looks like, by its parameters") {
    const Rgba8 painted = look_of({.surface = surfaces::paint, .parameters = {{{}, {0.5f, 0.2f, 0.1f, 0.0f}}}});
    const Rgba8 ordinary = look_of({.base_color = {}, .emissive = {0.5f, 0.2f, 0.1f}});
    CHECK(ordinary.r > 150);
    CHECK(is_near(painted, ordinary, 1));
}

TEST_CASE_FIXTURE(SurfacesFixture, "Lights fall on surfaces as on any other material") {
    const auto lit = [this](const render::MaterialDesc& material) {
        frame.background = {0.2f, 0.2f, 0.2f};
        frame.sun = render::Sun{.direction = {-0.3f, -0.4f, -1.0f}};
        frame.add_light(render::PointLight{.position = {0.5f, 0.5f, 1.0f}, .color = {0.2f, 0.1f, 0.0f}});
        return look_of(material);
    };
    const math::Vec3 color{0.3f, 0.5f, 0.2f};
    const Rgba8 ordinary = lit({.base_color = color, .roughness = 0.4f});
    const Rgba8 painted =
        lit({.roughness = 0.4f, .surface = surfaces::paint, .parameters = {{{color.x, color.y, color.z, 0.0f}}}});
    CHECK(ordinary.g > 100);
    CHECK(is_near(painted, ordinary, 1));
}

TEST_CASE_FIXTURE(SurfacesFixture, "Surfaces may turn the normal") {
    const auto lit = [this](math::Vec3 normal) {
        frame.sun = render::Sun{.direction = {0.0f, 0.0f, -1.0f}, .shadow_distance = 0.0f};
        return look_of({.surface = surfaces::paint,
                        .parameters = {{{0.5f, 0.5f, 0.5f, 0.0f}, {}, {normal.x, normal.y, normal.z, 1.0f}}}});
    };
    CHECK(lit({0.0f, 0.0f, 2.0f}).g > 150); // of any length
    CHECK(lit({1.0f, 0.0f, 0.0f}).g < 20);
}

TEST_CASE_FIXTURE(SurfacesFixture, "Surfaces know the frame's time") {
    const render::MaterialDesc pulse{.surface = surfaces::paint, .parameters = {{{}, {0.1f, 0.1f, 0.1f, 1.0f}}}};
    frame.time = 3.0f;
    const Rgba8 pulsing = look_of(pulse); // first: it clears the frame, and its time
    CHECK(is_near(pulsing, look_of({.base_color = {}, .emissive = {0.4f, 0.4f, 0.4f}}), 1));
}

TEST_CASE_FIXTURE(SurfacesFixture, "One mesh can have several surfaces in one frame") {
    const render::MeshId small = must(assets.add_mesh(render::make_box({0.3f, 0.3f, 0.3f})));
    const auto add_at = [&](float x, const render::MaterialDesc& material) {
        frame.add({.mesh = small,
                   .material = must(assets.add_material(material)),
                   .transform = {.translation = {x, 0.0f, 0.0f}}});
    };
    add_at(-0.8f, {.base_color = {}, .emissive = {0.5f, 0.0f, 0.0f}});
    add_at(0.0f, {.surface = surfaces::paint, .parameters = {{{}, {0.0f, 0.5f, 0.0f, 0.0f}}}});
    add_at(0.8f, {.base_color = {}, .emissive = {0.0f, 0.0f, 0.5f}, .surface = surfaces::halves});
    const Rgba8Image image = draw(camera);
    CHECK(image.at(18, 32).r > 150);
    CHECK(image.at(32, 32).g > 150);
    CHECK(image.at(46, 32).b > 150);
    CHECK(renderer.report().views[0].draw_calls == 3);
}

TEST_CASE_FIXTURE(SurfacesFixture, "Surfaces decide where a material is") {
    for (const render::AlphaMode alpha : {render::AlphaMode::Masked, render::AlphaMode::Transparent}) {
        clear_frame();
        frame.add({.mesh = square,
                   .material = must(assets.add_material({.base_color = {},
                                                         .emissive = {0.5f, 0.5f, 0.5f},
                                                         .alpha_mode = alpha,
                                                         .surface = surfaces::halves}))});
        const Rgba8Image image = draw(camera);
        CHECK(image.at(24, 32).g == 0);
        CHECK(image.at(40, 32).g > 150);
    }
}

TEST_CASE_FIXTURE(SurfacesFixture, "A masked surface throws the shadow of what is there") {
    const render::MeshId floor = must(assets.add_mesh(render::make_plane({40.0f, 40.0f})));
    const render::MeshId leaf = must(assets.add_mesh(render::make_plane({4.0f, 4.0f})));
    frame.sun = render::Sun{.direction = {0.0f, -1.0f, 0.0f}};
    frame.add({.mesh = floor});
    frame.add({.mesh = leaf,
               .material = must(assets.add_material(
                   {.alpha_mode = render::AlphaMode::Masked, .two_sided = true, .surface = surfaces::halves})),
               .transform = {.translation = {0.0f, 3.0f, 0.0f}}});
    // From below the leaf, along the floor: its shadow is right of the middle only.
    const Rgba8Image image = draw(render::camera_looking_at({0.0f, 1.5f, 3.0f}, {}));
    CHECK(image.at(40, 32).g < 20);
    CHECK(image.at(24, 32).g > 150);
}

TEST_CASE_FIXTURE(SurfacesFixture, "What is wrong with a surface is said") {
    const auto unknown = assets.add_material({.surface = render::SurfaceId{"no such thing"}});
    REQUIRE_FALSE(unknown.has_value());
    CHECK(unknown.error().code() == core::ErrorCode::InvalidArgument);

    const std::array twice{surfaces::paint, surfaces::halves, surfaces::paint};
    const auto created = render::create_renderer(device, {.target_format = k_format, .surfaces = twice});
    REQUIRE_FALSE(created.has_value());
    CHECK(created.error().code() == core::ErrorCode::InvalidArgument);
}
