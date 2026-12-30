// Meshes where they belong, in front of each other, in their colors.

#include "render_fixture.hpp"

#include <bytee/render/color.hpp>

namespace math = bytee::math;
namespace render = bytee::render;
using bytee::render::tests::center;
using bytee::render::tests::RenderFixture;
using bytee::render::tests::Rgba8;
using bytee::render::tests::Rgba8Image;

namespace {

constexpr Rgba8 k_background{0x20, 0x40, 0x60, 0xFF};
constexpr math::Vec4 k_red_tint{1.0f, 0.0f, 0.0f, 1.0f};
constexpr math::Vec4 k_green_tint{0.0f, 1.0f, 0.0f, 1.0f};

// Lit surfaces: the color is clear, its exact shade is not what these tests are about.
bool is_red(Rgba8 pixel) {
    return pixel.r > 160 && pixel.g < 120 && pixel.b < 140;
}
bool is_green(Rgba8 pixel) {
    return pixel.g > 160 && pixel.r < 120 && pixel.b < 140;
}

struct ObjectsFixture : RenderFixture {
    render::MeshId box = must(assets.add_mesh(render::make_box({0.5f, 0.5f, 0.5f})));
    render::Camera camera{.position = {0.0f, 0.0f, 4.0f}};

    ObjectsFixture() { light(); }

    void light() {
        frame.background = render::srgb(0x204060);
        frame.sun = render::Sun{.direction = -math::axis::z};
    }
};

} // namespace

TEST_CASE_FIXTURE(ObjectsFixture, "An object covers the middle of the picture, the background the rest") {
    frame.add({.mesh = box, .tint = k_red_tint});
    const Rgba8Image image = draw(camera);
    CHECK(is_red(center(image)));
    CHECK(image.at(2, 2) == k_background);
    CHECK(image.at(61, 61) == k_background);
}

TEST_CASE_FIXTURE(ObjectsFixture, "Right and up are right and up in the picture") {
    frame.add({.mesh = box, .transform = {.translation = {1.2f, 0.0f, 0.0f}}, .tint = k_red_tint});
    frame.add({.mesh = box, .transform = {.translation = {0.0f, 1.2f, 0.0f}}, .tint = k_green_tint});
    const Rgba8Image image = draw(camera);
    CHECK(is_red(image.at(49, 32)));
    CHECK(is_green(image.at(32, 14)));
    CHECK(image.at(14, 32) == k_background);
    CHECK(image.at(32, 49) == k_background);
}

TEST_CASE_FIXTURE(ObjectsFixture, "The nearer object hides the farther one, in any order") {
    const render::Object near{.mesh = box, .transform = {.translation = {0.0f, 0.0f, 1.5f}}, .tint = k_red_tint};
    const render::Object far{.mesh = box, .tint = k_green_tint};
    SUBCASE("near first") {
        frame.add(near);
        frame.add(far);
    }
    SUBCASE("far first") {
        frame.add(far);
        frame.add(near);
    }
    CHECK(is_red(center(draw(camera))));
}

TEST_CASE_FIXTURE(ObjectsFixture, "Transforms rotate and scale") {
    // A box made flat and tall, then turned a quarter: flat and wide.
    frame.add(
        {.mesh = box,
         .transform = {.rotation = math::from_axis_angle(math::axis::z, math::k_half_pi), .scale = {0.4f, 3.0f, 0.4f}},
         .tint = k_red_tint});
    const Rgba8Image image = draw(camera);
    CHECK(is_red(image.at(14, 32)));
    CHECK(is_red(image.at(49, 32)));
    CHECK(image.at(32, 20) == k_background);
}

TEST_CASE_FIXTURE(ObjectsFixture, "Several cameras see one frame") {
    frame.add({.mesh = box, .tint = k_red_tint});
    const std::array cameras{camera, render::Camera{.position = {0.0f, 0.0f, 4.0f},
                                                    .rotation = math::from_axis_angle(math::axis::y, math::k_pi)}};
    const std::vector<Rgba8Image> images = draw(cameras);
    CHECK(is_red(center(images[0])));
    CHECK(center(images[1]) == k_background); // it looks the other way
}

TEST_CASE_FIXTURE(ObjectsFixture, "A removed mesh is not drawn, nor is what takes its place") {
    frame.add({.mesh = box, .tint = k_red_tint});
    assets.remove(box);
    assets.remove(box); // nothing happens
    CHECK(center(draw(camera)) == k_background);
    CHECK_FALSE(assets.bounds(box).has_value());

    const render::MeshId sphere = must(assets.add_mesh(render::make_sphere(0.5f)));
    CHECK(sphere != box);
    CHECK(center(draw(camera)) == k_background);
    frame.add({.mesh = sphere, .tint = k_green_tint});
    CHECK(is_green(center(draw(camera))));
}

TEST_CASE_FIXTURE(ObjectsFixture, "Memory of removed meshes comes back only when no draw can use it") {
    frame.add({.mesh = box, .tint = k_red_tint});
    for (int i = 0; i < 8; ++i) { // each new box may take the place of an older one, never of the one just drawn
        CHECK(is_red(center(draw(camera))));
        assets.remove(box);
        box = must(assets.add_mesh(render::make_box({0.5f, 0.5f, 0.5f})));
        frame.clear();
        light();
        frame.add({.mesh = box, .tint = k_red_tint});
    }
}

TEST_CASE_FIXTURE(ObjectsFixture, "An empty frame is its background") {
    CHECK(center(draw(camera)) == k_background);
}

TEST_CASE_FIXTURE(ObjectsFixture, "draw() refuses no views and too many") {
    bytee::gpu::graph::RenderGraph graph{device};
    CHECK_FALSE(renderer.draw(graph, frame, std::span<const render::View>{}).has_value());
    const std::vector<render::View> views(render::k_max_views + 1);
    CHECK_FALSE(renderer.draw(graph, frame, views).has_value());
}
