// Smooth edges: what several samples per pixel and widened highlights do to the picture.

#include "render_fixture.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;
using bytee::render::tests::is_near;
using bytee::render::tests::RenderFixture;
using bytee::render::tests::Rgba8;
using bytee::render::tests::Rgba8Image;

namespace {

struct EdgeFixture : RenderFixture {
    // A glowing square in the dark, turned a little so that its edges cross pixels.
    Rgba8Image draw_square(std::uint32_t sample_count, float glow) {
        renderer = make_renderer(device, sample_count);
        frame.clear();
        frame.background = {};
        const render::MaterialId material =
            must(assets.add_material({.base_color = {}, .emissive = math::Vec3{glow, glow, glow}}));
        frame.add({.mesh = must(assets.add_mesh(render::make_box({1.0f, 1.0f, 0.1f}))),
                   .material = material,
                   .transform = {.rotation = math::from_axis_angle(math::axis::z, 0.2f)}});
        return draw(render::Camera{.position = {0.0f, 0.0f, 4.0f}});
    }
    static std::ptrdiff_t count_between(const Rgba8Image& image, int low, int high) {
        return std::ranges::count_if(image.pixels, [=](Rgba8 pixel) { return pixel.g > low && pixel.g < high; });
    }
};

} // namespace

TEST_CASE_FIXTURE(EdgeFixture, "Edges are smooth with several samples and jagged with one") {
    CHECK(count_between(draw_square(1, 0.5f), 15, 170) == 0);
    CHECK(count_between(draw_square(4, 0.5f), 15, 170) > 40);
    // 2 is not for every GPU: then it must be refused, not drawn some other way.
    if (const auto two = render::create_renderer(device, {.target_format = k_format, .sample_count = 2}); two) {
        CHECK(count_between(draw_square(2, 0.5f), 15, 170) > 20);
    } else {
        CHECK(two.error().code() == core::ErrorCode::NotSupported);
    }
}

TEST_CASE_FIXTURE(EdgeFixture, "Edges of very bright things are as smooth as others") {
    // Averaged before tone mapping, a quarter of 100 would still be white.
    CHECK(count_between(draw_square(4, 100.0f), 100, 240) > 40);
}

TEST_CASE_FIXTURE(RenderFixture, "The number of samples does not change flat colors") {
    frame.background = {0.2f, 0.4f, 0.6f};
    const Rgba8 one = [this] {
        renderer = make_renderer(device, 1);
        return bytee::render::tests::center(draw(render::Camera{}));
    }();
    renderer = make_renderer(device, 4);
    CHECK(is_near(bytee::render::tests::center(draw(render::Camera{})), one, 1));
}

TEST_CASE_FIXTURE(RenderFixture, "Impossible sample counts are refused when the renderer is created") {
    const auto created = render::create_renderer(device, {.sample_count = 3});
    REQUIRE_FALSE(created.has_value());
    CHECK(created.error().code() == core::ErrorCode::InvalidArgument);
}

TEST_CASE_FIXTURE(RenderFixture, "Highlights smaller than a pixel spread instead of flickering") {
    // Tiny polished balls: without widening, some hit the camera with the sun's full mirror image and most do not.
    frame.background = {};
    frame.sun = render::Sun{.direction = {0.0f, 0.0f, -1.0f}};
    const render::MaterialId polished =
        must(assets.add_material({.base_color = {1.0f, 1.0f, 1.0f}, .metallic = 1.0f, .roughness = 0.05f}));
    const render::MeshId ball = must(assets.add_mesh(render::make_sphere(0.09f, 32, 64)));
    for (int i = 0; i < 6; ++i) { // at different places within their pixels
        frame.add({.mesh = ball,
                   .material = polished,
                   .transform = {
                       .translation = {static_cast<float>(i) * 0.573f - 1.43f, 0.031f * static_cast<float>(i), 0.0f}}});
    }
    const Rgba8Image image = draw(render::Camera{.position = {0.0f, 0.0f, 4.0f}});
    int brightest = 0;
    int darkest = 255;
    for (int i = 0; i < 6; ++i) {
        const float x = static_cast<float>(i) * 0.573f - 1.43f;
        const auto column = static_cast<std::uint32_t>(32.0f + x / 4.0f / std::tan(math::radians(30.0f)) * 32.0f);
        int peak = 0;
        for (std::uint32_t row = 28; row < 36; ++row) {
            for (std::uint32_t dx = 0; dx < 5; ++dx) {
                peak = std::max(peak, int{image.at(column + dx - 2, row).g});
            }
        }
        brightest = std::max(brightest, peak);
        darkest = std::min(darkest, peak);
    }
    CHECK(darkest > 60);
    CHECK(brightest - darkest < 60);
}
