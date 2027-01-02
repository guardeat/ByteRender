// Why an object is not in the picture, and what draw() reports: checked against what is really drawn.

#include "render_fixture.hpp"

#include <bytee/render/explain.hpp>

#include <array>
#include <cstdint>
#include <limits>
#include <random>
#include <vector>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;
using bytee::render::ProblemKind;
using bytee::render::Visibility;
using bytee::render::tests::RenderFixture;
using bytee::render::tests::Rgba8;

namespace {

struct ExplainFixture : RenderFixture {
    static constexpr core::Extent2D k_picture{.width = k_size, .height = k_size};

    render::MeshId box = must(assets.add_mesh(render::make_box({0.5f, 0.5f, 0.5f})));
    render::Camera camera{.position = {0.0f, 0.0f, 5.0f}};

    void add(std::uint64_t tag, math::Vec3 position, math::Vec3 scale = {1.0f, 1.0f, 1.0f}) {
        frame.add({.mesh = box, .transform = {.translation = position, .scale = scale}, .tag = tag});
    }
    [[nodiscard]] Visibility ask(std::uint64_t tag) const {
        return render::explain(assets, frame, camera, k_picture, tag);
    }
};

} // namespace

TEST_CASE_FIXTURE(ExplainFixture, "Every reason is found") {
    constexpr float k_nan = std::numeric_limits<float>::quiet_NaN();
    add(1, {});
    add(2, {0.0f, 0.0f, 7.0f});
    add(3, {30.0f, 0.0f, 0.0f});
    add(4, {0.0f, 0.0f, -2000.0f});
    add(5, {}, {0.0f, 0.0f, 0.0f});
    add(6, {k_nan, 0.0f, 0.0f});
    frame.add({.tag = 7});
    CHECK(ask(1) == Visibility::Visible);
    CHECK(ask(2) == Visibility::BehindCamera);
    CHECK(ask(3) == Visibility::OutsideView);
    CHECK(ask(4) == Visibility::SmallerThanPixel);
    CHECK(ask(5) == Visibility::SmallerThanPixel);
    CHECK(ask(6) == Visibility::InvalidTransform);
    CHECK(ask(7) == Visibility::UnknownMesh);
    CHECK(ask(8) == Visibility::NotInFrame);

    assets.remove(box);
    CHECK(ask(1) == Visibility::UnknownMesh);
}

TEST_CASE_FIXTURE(ExplainFixture, "Of several reasons, the explanation names the one the report does") {
    const std::array<bytee::math::Mat4, 1> pose{}; // for a mesh without a skin
    const float infinite = std::numeric_limits<float>::infinity();
    frame.add({.mesh = box, .transform = {.translation = {infinite, 0.0f, 0.0f}}, .tag = 1}, pose);
    CHECK(ask(1) == Visibility::InvalidTransform);
    static_cast<void>(draw(camera));
    REQUIRE(renderer.report().problems.size() == 1);
    CHECK(renderer.report().problems[0].kind == render::ProblemKind::InvalidTransform);
}

TEST_CASE_FIXTURE(ExplainFixture, "Of several objects with one tag, a visible one decides") {
    add(1, {30.0f, 0.0f, 0.0f});
    CHECK(ask(1) == Visibility::OutsideView);
    add(1, {});
    CHECK(ask(1) == Visibility::Visible);
}

TEST_CASE_FIXTURE(ExplainFixture, "Static objects are explained too") {
    const std::array objects{render::Object{.mesh = box, .tag = 1},
                             render::Object{.mesh = box, .transform = {.translation = {0.0f, 0.0f, 9.0f}}, .tag = 2}};
    const render::StaticGroupId group = must(assets.add_static_group(objects));
    CHECK(ask(1) == Visibility::NotInFrame);
    frame.add(group);
    CHECK(ask(1) == Visibility::Visible);
    CHECK(ask(2) == Visibility::BehindCamera);
}

TEST_CASE_FIXTURE(ExplainFixture, "The explanation agrees with the picture") {
    frame.background = {};
    const render::MaterialId glowing = must(assets.add_material({.emissive = {1.0f, 1.0f, 1.0f}}));
    std::mt19937 engine{9}; // NOLINT: the same numbers every time
    std::uniform_real_distribution<float> place{-12.0f, 12.0f};
    int visible = 0;
    for (int i = 0; i < 60; ++i) {
        frame.clear();
        frame.background = {};
        frame.add({.mesh = box,
                   .material = glowing,
                   .transform = {.translation = {place(engine), place(engine), place(engine)}},
                   .tag = 1});
        bool drawn = false;
        for (const Rgba8 pixel : draw(camera).pixels) {
            drawn = drawn || pixel.r > 0;
        }
        const Visibility answer = ask(1);
        if (drawn) {
            CHECK(answer == Visibility::Visible);
        }
        CHECK((answer == Visibility::Visible) == (renderer.report().views.front().objects == 1));
        visible += drawn ? 1 : 0;
    }
    CHECK(visible > 5);
}

TEST_CASE_FIXTURE(ExplainFixture, "The report counts what was drawn and names what was wrong") {
    const render::MaterialId material = must(assets.add_material({}));
    const render::StaticGroupId group = must(assets.add_static_group(std::array{render::Object{.mesh = box}}));
    add(1, {});
    add(2, {1.0f, 0.0f, 0.0f});
    add(3, {30.0f, 0.0f, 0.0f});
    frame.add(group);
    const std::array cameras{camera, render::Camera{.position = {30.0f, 0.0f, 5.0f}}};
    static_cast<void>(draw(cameras));
    REQUIRE(renderer.report().views.size() == 2);
    CHECK(renderer.report().views[0].objects == 3);
    CHECK(renderer.report().views[0].draw_calls == 1);
    CHECK(renderer.report().views[0].triangles == 36);
    CHECK(renderer.report().views[1].objects == 1);
    CHECK(renderer.report().problems.empty());

    assets.remove(material);
    assets.remove(group);
    frame.add({.mesh = box, .material = material, .tag = 40});
    frame.add({.tag = 50});
    frame.add({.tag = 51});
    add(60, {std::numeric_limits<float>::infinity(), 0.0f, 0.0f});
    static_cast<void>(draw(camera));
    const auto problem = [this](ProblemKind kind) {
        for (const render::Problem& found : renderer.report().problems) {
            if (found.kind == kind) {
                return found;
            }
        }
        return render::Problem{};
    };
    CHECK(renderer.report().problems.size() == 4);
    CHECK(problem(ProblemKind::UnknownMaterial).first_tag == 40);
    CHECK(problem(ProblemKind::UnknownMesh).first_tag == 50);
    CHECK(problem(ProblemKind::UnknownMesh).count == 2);
    CHECK(problem(ProblemKind::InvalidTransform).first_tag == 60);
    CHECK(problem(ProblemKind::UnknownStaticGroup).count == 1);
    CHECK_FALSE(to_string(ProblemKind::UnknownMesh).empty());
}
