// Bright things glow, and nothing else changes.

#include "render_fixture.hpp"

#include <bytee/math/scalar.hpp>

#include <algorithm>
#include <cstdint>

namespace math = bytee::math;
namespace render = bytee::render;
using bytee::render::tests::center;
using bytee::render::tests::is_near;
using bytee::render::tests::RenderFixture;
using bytee::render::tests::Rgba8;
using bytee::render::tests::Rgba8Image;

namespace {

struct BloomFixture : RenderFixture {
    render::Camera camera{.position = {0.0f, 0.0f, 4.0f}};

    void add_lamp(float glow) {
        frame.background = {};
        frame.add({.mesh = must(assets.add_mesh(render::make_box({0.4f, 0.4f, 0.1f}))),
                   .material = must(assets.add_material({.base_color = {}, .emissive = {glow, glow, glow}}))});
    }
};

} // namespace

TEST_CASE_FIXTURE(BloomFixture, "Bright things glow, and the more the brighter they are") {
    add_lamp(1.0f);
    CHECK(draw(camera).at(14, 32).g == 0);
    camera.bloom = 0.2f;
    const int faint = draw(camera).at(14, 32).g;
    frame.clear();
    add_lamp(20.0f);
    const Rgba8Image bright = draw(camera);
    CHECK(faint > 2);
    CHECK(bright.at(14, 32).g > faint + 20);
    CHECK(bright.at(14, 32).g > bright.at(4, 32).g); // it fades
    CHECK(center(bright).g > 240);
}

TEST_CASE_FIXTURE(BloomFixture, "The glow is round: the same in all directions") {
    add_lamp(20.0f);
    camera.bloom = 0.2f;
    const Rgba8Image image = draw(camera);
    for (const std::uint32_t distance : {18u, 24u, 30u}) {
        const Rgba8 left = image.at(31 - distance, 32);
        CHECK(is_near(left, image.at(32 + distance, 32), 3));
        CHECK(is_near(left, image.at(32, 31 - distance), 3));
        CHECK(is_near(left, image.at(32, 32 + distance), 3));
    }
}

TEST_CASE_FIXTURE(BloomFixture, "Even pictures do not change, however strong it is") {
    frame.background = {0.2f, 0.4f, 0.7f};
    const Rgba8 without = center(draw(camera));
    camera.bloom = 1.0f;
    const Rgba8Image with = draw(camera);
    CHECK(std::ranges::all_of(with.pixels, [&](Rgba8 pixel) { return is_near(pixel, without, 1); }));
}
