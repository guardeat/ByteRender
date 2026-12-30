// Debug lines: exactly their color, over everything.

#include "render_fixture.hpp"

#include <bytee/render/color.hpp>

#include <array>

namespace math = bytee::math;
namespace render = bytee::render;
using bytee::render::tests::is_near;
using bytee::render::tests::RenderFixture;
using bytee::render::tests::Rgba8;
using bytee::render::tests::Rgba8Image;

namespace {

// Lines are thin: is there a pixel of the color near this one?
bool has_color_near(const Rgba8Image& image, std::uint32_t x, std::uint32_t y, Rgba8 color) {
    for (std::uint32_t dy = 0; dy < 3; ++dy) {
        for (std::uint32_t dx = 0; dx < 3; ++dx) {
            if (is_near(image.at(x + dx - 1, y + dy - 1), color, 1)) {
                return true;
            }
        }
    }
    return false;
}

} // namespace

TEST_CASE_FIXTURE(RenderFixture, "Lines are drawn over objects, in their color") {
    const render::Camera camera{.position = {0.0f, 0.0f, 4.0f}};
    frame.background = render::srgb(0x101010);
    frame.add({.mesh = must(assets.add_mesh(render::make_box({1.0f, 1.0f, 1.0f})))});
    frame.add_line({-3.0f, 0.0f, -2.0f}, {3.0f, 0.0f, -2.0f}, math::extend(render::srgb(0xFF8000), 1.0f)); // behind it
    const std::array upright{render::LineVertex{.position = {0.0f, -3.0f, 0.0f}, .color = {0.0f, 1.0f, 0.0f, 1.0f}},
                             render::LineVertex{.position = {0.0f, 3.0f, 0.0f}, .color = {0.0f, 1.0f, 0.0f, 1.0f}}};
    frame.add_lines(upright);
    const Rgba8Image image = draw(camera);
    CHECK(has_color_near(image, 24, 32, {0xFF, 0x80, 0x00, 0xFF}));
    CHECK(has_color_near(image, 60, 32, {0xFF, 0x80, 0x00, 0xFF}));
    CHECK(has_color_near(image, 32, 10, {0x00, 0xFF, 0x00, 0xFF}));
    CHECK_FALSE(has_color_near(image, 10, 10, {0x00, 0xFF, 0x00, 0xFF}));

    frame.clear();
    CHECK(frame.line_vertices().empty());
}

TEST_CASE_FIXTURE(RenderFixture, "Lines can be see-through") {
    frame.background = {0.5f, 0.5f, 0.5f};
    frame.add_line({-3.0f, 0.0f, -2.0f}, {3.0f, 0.0f, -2.0f}, {1.0f, 0.0f, 0.0f, 0.5f});
    CHECK(has_color_near(draw(render::Camera{}), 32, 32, {225, 137, 137, 255})); // half way in linear light
}
