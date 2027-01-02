// Surfaces that move the vertices of their meshes (tests/shaders/shift.glsl).

#include "painted_shift.surface.hpp"
#include "render_fixture.hpp"
#include "shift.surface.hpp"

#include <bytee/render/explain.hpp>

#include <algorithm>
#include <array>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;
namespace surfaces = bytee::render::tests::surfaces;
using bytee::render::tests::center;
using bytee::render::tests::is_near;
using bytee::render::tests::RenderFixture;
using bytee::render::tests::Rgba8;
using bytee::render::tests::Rgba8Image;

namespace {

constexpr std::array k_surfaces{surfaces::shift, surfaces::painted_shift};

struct MovingFixture : RenderFixture {
    const render::Camera camera{.position = {0.0f, 0.0f, 5.0f}};
    render::MeshId box;
    render::MaterialId plain; // stays where it is, and looks the same

    MovingFixture() {
        renderer = make_renderer(device, 4, k_surfaces);
        box = must(assets.add_mesh(render::make_box({0.5f, 0.5f, 0.5f})));
        plain = must(assets.add_material({}));
        frame.background = {0.1f, 0.1f, 0.1f};
    }
    // Moves by `offset`, at most by `max_offset`.
    render::MaterialId shift(math::Vec3 offset, float max_offset) {
        return must(assets.add_material({.surface = surfaces::shift,
                                         .parameters = {{{}, {}, {}, {offset.x, offset.y, offset.z, 0.0f}}},
                                         .max_offset = max_offset}));
    }
    static bool same(const Rgba8Image& a, const Rgba8Image& b) {
        return std::ranges::equal(a.pixels, b.pixels, [](Rgba8 x, Rgba8 y) { return is_near(x, y, 2); });
    }
};

} // namespace

TEST_CASE_FIXTURE(MovingFixture, "Moved vertices look as if the object were there, its shadow too") {
    const render::MeshId floor = must(assets.add_mesh(render::make_plane({40.0f, 40.0f})));
    const auto draw_box = [&](const render::Object& object) {
        frame.clear();
        frame.sun = render::Sun{.direction = {0.5f, -1.0f, -0.5f}};
        frame.add({.mesh = floor, .transform = {.translation = {0.0f, -1.0f, 0.0f}}});
        frame.add(object);
        return draw(camera);
    };
    const Rgba8Image moved = draw_box({.mesh = box, .material = shift({0.7f, 0.5f, 0.3f}, 2.0f)});
    const Rgba8Image placed =
        draw_box({.mesh = box, .material = plain, .transform = {.translation = {0.7f, 0.5f, 0.3f}}});
    CHECK(same(moved, placed));
    CHECK_FALSE(same(placed, draw_box({.mesh = box, .material = plain})));
}

TEST_CASE_FIXTURE(MovingFixture, "Vertices move no farther than max_offset") {
    frame.add({.mesh = box, .material = shift({10.0f, 0.0f, 0.0f}, 1.0f)});
    const Rgba8Image moved = draw(camera);
    frame.clear();
    frame.background = {0.1f, 0.1f, 0.1f};
    frame.add({.mesh = box, .material = plain, .transform = {.translation = {1.0f, 0.0f, 0.0f}}});
    CHECK(same(moved, draw(camera)));
}

TEST_CASE_FIXTURE(MovingFixture, "An object is drawn if its vertices may move into view") {
    const render::Object outside{.mesh = box,
                                 .material = shift({-20.0f, 0.0f, 0.0f}, 20.0f),
                                 .transform = {.translation = {20.0f, 0.0f, 0.0f}},
                                 .tag = 7};
    const auto is_seen = [&] { return center(draw(camera)).g > 150; };
    frame.background = {};
    frame.add_light(render::PointLight{.position = {0.0f, 0.0f, 3.0f}, .color = {3.0f, 3.0f, 3.0f}});

    SUBCASE("on its own") {
        frame.add(outside);
        CHECK(is_seen());
        CHECK(render::explain(assets, frame, camera, {64, 64}, 7) == render::Visibility::Visible);
    }
    SUBCASE("in a static group, whose material changes later") {
        const render::MaterialDesc moving = {
            .surface = surfaces::shift, .parameters = {{{}, {}, {}, {-20.0f, 0.0f, 0.0f, 0.0f}}}, .max_offset = 20.0f};
        render::Object object = outside;
        object.material = must(assets.add_material({}));
        frame.add(must(assets.add_static_group({&object, 1})));
        CHECK_FALSE(is_seen());
        CHECK(assets.set_material(object.material, moving).has_value());
        CHECK(is_seen());
    }
    SUBCASE("in a pose") {
        render::MeshData posed = render::make_box({0.5f, 0.5f, 0.5f});
        posed.skin.assign(posed.vertices.size(), {.joints = {0, 0, 0, 0}, .weights = {1.0f, 0.0f, 0.0f, 0.0f}});
        render::Object object = outside;
        object.mesh = must(assets.add_mesh(posed));
        frame.add(object, std::array{math::to_mat4(math::Transform{})});
        CHECK(is_seen());
    }
}

TEST_CASE_FIXTURE(MovingFixture, "One surface can do both, with the same parameters and time") {
    frame.background = {};
    frame.time = 2.0f;
    frame.add(
        {.mesh = box,
         .material = must(assets.add_material({.surface = surfaces::painted_shift,
                                               .parameters = {{{}, {0.0f, 0.5f, 0.0f, 0.0f}, {0.5f, 0.0f, 0.0f, 0.0f}}},
                                               .max_offset = 5.0f}))});
    const Rgba8Image image = draw(camera);
    CHECK(image.at(20, 32).g == 0);
    CHECK(image.at(43, 32).g > 150); // one unit to the right
    CHECK(image.at(43, 32).r == 0);
}

TEST_CASE_FIXTURE(MovingFixture, "How far vertices move must be said") {
    for (const float max_offset : {0.0f, -1.0f}) {
        const auto added = assets.add_material({.surface = surfaces::shift, .max_offset = max_offset});
        REQUIRE_FALSE(added.has_value());
        CHECK(added.error().code() == core::ErrorCode::InvalidArgument);
    }
}
