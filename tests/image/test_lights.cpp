// Point and spot lights.

#include "render_fixture.hpp"

#include <cmath>
#include <cstdint>

namespace math = bytee::math;
namespace render = bytee::render;
using bytee::render::tests::center;
using bytee::render::tests::RenderFixture;
using bytee::tests::Rgba8Image;

namespace {

// A white wall 8 units wide that fills the picture, in the dark.
struct LightsFixture : RenderFixture {
    render::MeshId wall = must(assets.add_mesh(render::make_box({20.0f, 20.0f, 0.5f})));
    render::MaterialId white = must(assets.add_material({.base_color = {1.0f, 1.0f, 1.0f}, .roughness = 1.0f}));
    render::Camera camera{.position = {0.0f, 0.0f, 10.0f}, .vertical_fov = 2.0f * std::atan(0.4f)};

    LightsFixture() { begin_frame(); }
    void begin_frame() {
        frame.clear();
        frame.background = {};
        frame.add({.mesh = wall, .material = white, .transform = {.translation = {0.0f, 0.0f, -0.5f}}});
    }
    static int shade_at(const Rgba8Image& image, float x, float y) {
        return image.at(static_cast<std::uint32_t>(32.0f + x * 8.0f), static_cast<std::uint32_t>(32.0f - y * 8.0f)).g;
    }
};

} // namespace

TEST_CASE_FIXTURE(LightsFixture, "A light of intensity 1 makes a white wall white from a distance of 1") {
    frame.add_light(render::PointLight{.position = {0.0f, 0.0f, 1.0f}, .intensity = 0.7f, .range = 100.0f});
    const int near = center(draw(camera)).g;
    CHECK(std::abs(near - 217) <= 6); // 0.7 as sRGB
    begin_frame();
    frame.add_light(render::PointLight{.position = {0.0f, 0.0f, 2.0f}, .intensity = 2.8f, .range = 100.0f});
    CHECK(std::abs(center(draw(camera)).g - near) <= 4); // twice as far, four times as strong
}

TEST_CASE_FIXTURE(LightsFixture, "Point lights end at their range") {
    frame.add_light(render::PointLight{
        .position = {-2.0f, 1.0f, 0.5f}, .color = {0.0f, 1.0f, 0.0f}, .intensity = 0.2f, .range = 1.5f});
    const Rgba8Image image = draw(camera);
    CHECK(shade_at(image, -2.0f, 1.0f) > 200);
    CHECK(shade_at(image, -2.0f, -1.0f) == 0);
    CHECK(shade_at(image, 2.0f, 1.0f) == 0);
    CHECK(image.at(16, 24).r == 0);
}

TEST_CASE_FIXTURE(LightsFixture, "Spot lights light a circle") {
    frame.add_light(render::SpotLight{.position = {1.0f, 0.0f, 2.0f},
                                      .direction = {0.0f, 0.0f, -3.0f},
                                      .intensity = 3.0f,
                                      .inner_angle = 0.4f,
                                      .outer_angle = 0.5f});
    const Rgba8Image image = draw(camera);
    CHECK(shade_at(image, 1.0f, 0.0f) > 200);
    CHECK(shade_at(image, 1.6f, 0.0f) > 150);
    CHECK(shade_at(image, 2.3f, 0.0f) == 0);
    CHECK(shade_at(image, 1.0f, 1.3f) == 0);
    CHECK(shade_at(image, -0.3f, 0.0f) == 0);
}

TEST_CASE_FIXTURE(LightsFixture, "Lights behind a surface do not shine through") {
    frame.add_light(render::PointLight{.position = {0.0f, 0.0f, -2.0f}, .intensity = 50.0f});
    CHECK(center(draw(camera)).g == 0);
}

TEST_CASE_FIXTURE(LightsFixture, "Many lights light evenly, without seams between tiles") {
    for (int y = -12; y <= 12; ++y) {
        for (int x = -12; x <= 12; ++x) {
            frame.add_light(
                render::PointLight{.position = {static_cast<float>(x) * 0.5f, static_cast<float>(y) * 0.5f, 1.0f},
                                   .intensity = 0.05f,
                                   .range = 2.0f});
        }
    }
    const Rgba8Image image = draw(camera);
    const int middle = center(image).g;
    CHECK(middle > 100);
    for (std::uint32_t y = 0; y < image.height; ++y) {
        for (std::uint32_t x = 0; x < image.width; ++x) {
            CHECK(std::abs(image.at(x, y).g - middle) <= 6);
        }
    }
    CHECK(renderer.report().problems.empty());
}

TEST_CASE_FIXTURE(LightsFixture, "Too many lights are reported") {
    for (int i = 0; i < 1030; ++i) {
        frame.add_light(render::PointLight{.position = {0.0f, 0.0f, 1.0f}, .intensity = 0.0001f});
    }
    static_cast<void>(draw(camera));
    REQUIRE(renderer.report().problems.size() == 1);
    CHECK(renderer.report().problems[0].kind == render::ProblemKind::TooManyLights);
    CHECK(renderer.report().problems[0].count == 6);
}
