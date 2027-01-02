// Masked, transparent and two-sided materials.

#include "render_fixture.hpp"

#include <bytee/render/explain.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;
using bytee::render::tests::center;
using bytee::render::tests::is_near;
using bytee::render::tests::RenderFixture;
using bytee::render::tests::Rgba8;
using bytee::tests::Rgba8Image;

namespace {

struct AlphaFixture : RenderFixture {
    render::MeshId pane = must(assets.add_mesh(render::make_box({1.0f, 1.0f, 0.01f})));
    render::MeshId plane = must(assets.add_mesh(render::make_plane({2.0f, 2.0f}))); // seen from above only
    render::Camera camera{.position = {0.0f, 0.0f, 3.0f}};

    AlphaFixture() { frame.background = {}; }
    // Glows, so that no light matters.
    render::MaterialId glowing(math::Vec3 color, render::AlphaMode alpha, float opacity) {
        return must(assets.add_material(
            {.base_color = {}, .roughness = 1.0f, .emissive = color, .alpha_mode = alpha, .opacity = opacity}));
    }
    void add_pane(render::MaterialId material, float z, float opacity = 1.0f) {
        frame.add({.mesh = pane,
                   .material = material,
                   .transform = {.translation = {0.0f, 0.0f, z}},
                   .tint = {1.0f, 1.0f, 1.0f, opacity}});
    }
};

constexpr math::Vec3 k_red{0.5f, 0.0f, 0.0f};
constexpr math::Vec3 k_green{0.0f, 0.5f, 0.0f};

} // namespace

TEST_CASE_FIXTURE(AlphaFixture, "The nearer of two panes hides more, in whatever order they are added") {
    const render::MaterialId red = glowing(k_red, render::AlphaMode::Transparent, 0.7f);
    const render::MaterialId green = glowing(k_green, render::AlphaMode::Transparent, 0.7f);
    add_pane(red, 0.5f);
    add_pane(green, -0.5f);
    const Rgba8 first = center(draw(camera));
    CHECK(first.r > first.g + 40);
    CHECK(first.g > 40);
    clear_frame();
    add_pane(green, -0.5f);
    add_pane(red, 0.5f);
    CHECK(is_near(center(draw(camera)), first, 1));
}

TEST_CASE_FIXTURE(AlphaFixture, "Panes are hidden by what is solid in front of them, and show what is behind") {
    const render::MaterialId glass = glowing(k_red, render::AlphaMode::Transparent, 0.5f);
    const render::MaterialId solid = glowing(k_green, render::AlphaMode::Opaque, 0.0f); // opacity means nothing here
    add_pane(glass, -0.5f);
    add_pane(solid, 0.5f);
    CHECK(center(draw(camera)).r == 0);
    clear_frame();
    add_pane(glass, 0.5f);
    add_pane(solid, -0.5f);
    const Rgba8 both = center(draw(camera));
    CHECK(both.r > 60);
    CHECK(both.g > 60);
}

TEST_CASE_FIXTURE(AlphaFixture, "The tint fades a transparent object, down to not drawing it") {
    const render::MaterialId glass = glowing(k_red, render::AlphaMode::Transparent, 1.0f);
    add_pane(glass, 0.0f, 0.3f);
    const int faint = center(draw(camera)).r;
    CHECK(faint > 20);
    CHECK(faint < 130);
    clear_frame();
    add_pane(glass, 0.0f, 0.0f);
    CHECK(center(draw(camera)).r == 0);
    CHECK(renderer.report().views[0].objects == 0);
    CHECK(render::explain(assets, frame, camera, {64, 64}, 0) == render::Visibility::FullyTransparent);
}

TEST_CASE_FIXTURE(AlphaFixture, "A static group follows its material when that becomes transparent") {
    const render::MaterialId material = glowing(k_red, render::AlphaMode::Opaque, 1.0f);
    const std::array objects{render::Object{.mesh = pane, .material = material}};
    const render::StaticGroupId group = must(assets.add_static_group(objects));
    frame.add(group);
    const int solid = center(draw(camera)).r;
    REQUIRE(
        assets
            .set_material(
                material,
                {.base_color = {}, .emissive = k_red, .alpha_mode = render::AlphaMode::Transparent, .opacity = 0.3f})
            .has_value());
    CHECK(center(draw(camera)).r < solid - 40);
}

TEST_CASE_FIXTURE(AlphaFixture, "Masked surfaces are there or not, with smooth edges and shadows with holes") {
    std::array<Rgba8, 16> texels{}; // the left half is a hole
    for (std::size_t i = 0; i < texels.size(); ++i) {
        texels[i] = {.r = 255, .g = 255, .b = 255, .a = static_cast<std::uint8_t>(i % 4 < 2 ? 0 : 255)};
    }
    const render::TextureId texture =
        must(assets.add_texture({.width = 4, .height = 4, .pixels = std::as_bytes(std::span{texels})}));
    const render::MaterialId leaf = must(assets.add_material({.base_color = {},
                                                              .base_color_texture = texture,
                                                              .emissive = k_green,
                                                              .alpha_mode = render::AlphaMode::Masked}));
    add_pane(leaf, 0.0f);
    const Rgba8Image image = draw(camera);
    CHECK(image.at(24, 32).g == 0);
    CHECK(image.at(40, 32).g > 150);

    // The sun shines straight at a wall through the pane.
    const render::MaterialId white = must(assets.add_material({.roughness = 1.0f}));
    clear_frame();
    frame.sun = render::Sun{.direction = {0.0f, 0.0f, -1.0f}, .shadow_distance = 20.0f};
    frame.add({.mesh = pane,
               .material = white,
               .transform = {.translation = {0.0f, 0.0f, -2.0f}, .scale = {9.0f, 9.0f, 1.0f}}});
    add_pane(leaf, 4.0f); // behind the camera
    const Rgba8Image wall = draw(camera);
    CHECK(wall.at(29, 32).g > 100);
    CHECK(wall.at(35, 32).g < wall.at(29, 32).g / 2);
}

TEST_CASE_FIXTURE(AlphaFixture, "A masked surface that just reaches its cutoff is all there") {
    const auto green_at = [&](float opacity) {
        clear_frame();
        add_pane(must(assets.add_material({.base_color = {},
                                           .emissive = k_green,
                                           .alpha_mode = render::AlphaMode::Masked,
                                           .opacity = opacity,
                                           .alpha_cutoff = 1.0f})),
                 0.0f);
        return center(draw(camera)).g;
    };
    CHECK(green_at(1.0f) > 150);
    CHECK(green_at(0.99f) == 0);
}

TEST_CASE_FIXTURE(AlphaFixture, "Two-sided surfaces are seen from behind, lit on the side that is seen") {
    const auto look = [&](bool two_sided, float sun_y) {
        clear_frame();
        frame.sun = render::Sun{.direction = {0.0f, sun_y, 0.0f}, .shadow_distance = 0.0f};
        frame.add({.mesh = plane, .material = must(assets.add_material({.roughness = 1.0f, .two_sided = two_sided}))});
        return center(draw(render::camera_looking_at({0.0f, -2.0f, 0.5f}, {}))).g;
    };
    CHECK(look(false, 1.0f) == 0);
    CHECK(look(true, 1.0f) > 150); // the light travels up, onto the side the camera sees
    CHECK(look(true, -1.0f) < 20);
}
