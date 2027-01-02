// The sky, computed or from a texture: what is seen of it and what it lights.

#include "render_fixture.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;
using bytee::render::tests::center;
using bytee::render::tests::is_near;
using bytee::render::tests::RenderFixture;
using bytee::tests::Rgba8;

namespace {

struct SkyFixture : RenderFixture {
    static constexpr math::Vec3 k_ahead{0.0f, 0.0f, -1.0f};
    static constexpr math::Vec3 k_up{0.0f, 1.0f, -0.001f};

    void begin_frame(math::Vec3 to_sun) {
        frame.clear();
        frame.sun = render::Sun{.direction = -to_sun};
        frame.sky = render::Sky{};
    }
    Rgba8 seen_towards(math::Vec3 direction) {
        render::Camera camera = render::camera_looking_at({}, direction);
        camera.vertical_fov = 0.1f; // one direction, not a view
        return center(draw(camera));
    }

    // A panorama whose left half (-x) has one color and its right half another.
    render::SkyTextureId add_two_colored_sky(math::Vec3 left, math::Vec3 right) {
        constexpr std::uint32_t k_width = 128;
        constexpr std::uint32_t k_height = 64;
        std::vector<math::Vec3> pixels;
        for (std::uint32_t i = 0; i < k_width * k_height; ++i) {
            pixels.push_back(i % k_width < k_width / 2 ? left : right);
        }
        return must(assets.add_sky_texture({.width = k_width, .height = k_height, .pixels = pixels}));
    }
};

int brightness(Rgba8 color) {
    return color.r + color.g + color.b;
}

} // namespace

TEST_CASE_FIXTURE(SkyFixture, "The sky is blue at noon, brighter at the horizon") {
    begin_frame({0.3f, 1.0f, 0.3f});
    const Rgba8 above = seen_towards({0.0f, 1.0f, -0.8f});
    const Rgba8 horizon = seen_towards({0.0f, 0.02f, -1.0f});
    CHECK(above.b > above.g);
    CHECK(above.g > above.r);
    CHECK(brightness(horizon) > brightness(above));
}

TEST_CASE_FIXTURE(SkyFixture, "It is red where the sun sets, and dark afterwards") {
    begin_frame({0.0f, 0.02f, -1.0f});
    const Rgba8 sunset = seen_towards({0.12f, 0.03f, -1.0f});
    CHECK(sunset.r > sunset.g);
    CHECK(sunset.g > sunset.b);

    begin_frame({0.0f, -0.5f, -1.0f});
    CHECK(brightness(seen_towards(k_up)) < 60);
    begin_frame({0.0f, 1.0f, 0.0f});
    frame.sun.reset();
    CHECK(brightness(seen_towards(k_up)) < 60);
}

TEST_CASE_FIXTURE(SkyFixture, "The sun is seen where its light comes from") {
    const math::Vec3 to_sun = math::normalize(math::Vec3{0.2f, 0.6f, -1.0f});
    begin_frame(to_sun);
    frame.sky->haze = 0.0f;
    CHECK(brightness(seen_towards(to_sun)) > 740);
    CHECK(brightness(seen_towards(to_sun + math::Vec3{0.1f, 0.0f, 0.0f})) < 600);
}

TEST_CASE_FIXTURE(SkyFixture, "Sunlight reddens when the sun is low and ends when it has set") {
    const render::MeshId wall = must(assets.add_mesh(render::make_box({4.0f, 4.0f, 0.5f})));
    const render::MaterialId matte = must(assets.add_material({.base_color = {0.6f, 0.6f, 0.6f}, .roughness = 1.0f}));
    const auto wall_color = [&](math::Vec3 to_sun) {
        begin_frame(to_sun);
        frame.sky->intensity = 0.0f; // the sun alone
        frame.add({.mesh = wall, .material = matte});
        return center(draw(render::camera_looking_at({0.0f, 0.0f, 3.0f}, {})));
    };
    const Rgba8 high = wall_color({0.0f, 1.0f, 1.0f});
    const Rgba8 low = wall_color({0.0f, 0.06f, 1.0f});
    CHECK(high.r - high.b < 20);
    CHECK(low.r - low.b > 40);
    CHECK(brightness(wall_color({0.0f, -0.1f, 1.0f})) < 6);
    CHECK(renderer.report().views[0].shadow_draw_calls == 0);
}

TEST_CASE_FIXTURE(SkyFixture, "A texture is seen the right way around and lights from its sides") {
    begin_frame({0.0f, 1.0f, 0.0f});
    frame.sun.reset();
    frame.sky->texture = add_two_colored_sky({0.6f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.6f});
    const render::MeshId ball = must(assets.add_mesh(render::make_sphere(1.0f, 32, 64)));
    CHECK(seen_towards({-1.0f, 0.0f, -0.2f}).r > 150);
    CHECK(seen_towards({-1.0f, 0.0f, -0.2f}).b < 5);
    CHECK(seen_towards({1.0f, 0.0f, 0.2f}).b > 150);
    CHECK(seen_towards({1.0f, 0.5f, 0.2f}).r < 5);

    for (const float metallic : {0.0f, 1.0f}) {
        CAPTURE(metallic);
        begin_frame({0.0f, 1.0f, 0.0f});
        frame.sun.reset();
        frame.sky->texture = add_two_colored_sky({0.6f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.6f});
        frame.add({.mesh = ball,
                   .material = must(assets.add_material(
                       {.base_color = {1.0f, 1.0f, 1.0f}, .metallic = metallic, .roughness = 1.0f - metallic}))});
        const auto image = draw(render::camera_looking_at({0.0f, 0.0f, 3.0f}, {}));
        CHECK(image.at(18, 32).r > image.at(18, 32).b + 60);
        CHECK(image.at(46, 32).b > image.at(46, 32).r + 60);
    }
}

TEST_CASE_FIXTURE(SkyFixture, "What stands in an even sky disappears in it") {
    const render::MeshId ball = must(assets.add_mesh(render::make_sphere(1.0f, 32, 64)));
    const render::SkyTextureId even = add_two_colored_sky({0.4f, 0.5f, 0.6f}, {0.4f, 0.5f, 0.6f});
    const auto begin = [&] {
        begin_frame({0.0f, 1.0f, 0.0f});
        frame.sun.reset();
        frame.sky = render::Sky{.texture = even, .intensity = 0.5f};
    };
    begin();
    const Rgba8 sky = seen_towards(k_ahead);
    for (const float roughness : {0.0f, 0.5f, 1.0f}) { // a white surface returns all light, a mirror too
        CAPTURE(roughness);
        begin();
        frame.add({.mesh = ball,
                   .material = must(assets.add_material({.base_color = {1.0f, 1.0f, 1.0f}, .roughness = roughness}))});
        CHECK(is_near(center(draw(render::camera_looking_at({0.0f, 0.0f, 3.0f}, {}))), sky, 3));
    }
}

TEST_CASE_FIXTURE(SkyFixture, "A sky without its texture is computed, and reported") {
    begin_frame({0.3f, 1.0f, 0.3f});
    const Rgba8 computed = seen_towards({0.0f, 1.0f, -0.8f});
    CHECK(renderer.report().problems.empty());
    frame.sky->texture = add_two_colored_sky({}, {});
    CHECK(brightness(seen_towards({0.0f, 1.0f, -0.8f})) == 0);
    assets.remove(frame.sky->texture);
    CHECK(is_near(seen_towards({0.0f, 1.0f, -0.8f}), computed));
    REQUIRE(renderer.report().problems.size() == 1);
    CHECK(renderer.report().problems[0].kind == render::ProblemKind::UnknownSkyTexture);
}

TEST_CASE_FIXTURE(RenderFixture, "Sky textures with too few colors are refused") {
    const std::array<math::Vec3, 3> pixels{};
    const auto added = assets.add_sky_texture({.width = 2, .height = 2, .pixels = pixels});
    REQUIRE_FALSE(added.has_value());
    CHECK(added.error().code() == core::ErrorCode::InvalidArgument);
    CHECK_FALSE(assets.add_sky_texture({}).has_value());
}
