// A static group looks exactly like the same objects in the frame.

#include "render_fixture.hpp"

#include <bytee/render/color.hpp>

#include <array>
#include <limits>
#include <vector>

namespace math = bytee::math;
namespace render = bytee::render;
using bytee::render::tests::center;
using bytee::render::tests::RenderFixture;
using bytee::render::tests::Rgba8;
using bytee::render::tests::Rgba8Image;

namespace {

struct StaticGroupsFixture : RenderFixture {
    render::MeshId box = must(assets.add_mesh(render::make_box({0.5f, 0.5f, 0.5f})));
    render::MeshId sphere = must(assets.add_mesh(render::make_sphere(0.6f)));
    render::MaterialId green = must(assets.add_material({.base_color = {0.0f, 1.0f, 0.0f}}));
    render::Camera camera{.position = {0.0f, 0.0f, 6.0f}};

    void begin_frame() {
        frame.clear();
        frame.sun = render::Sun{};
    }
    // A wall of many objects, around and beside what the camera sees.
    [[nodiscard]] std::vector<render::Object> wall() const {
        std::vector<render::Object> objects;
        for (int i = 0; i < 900; ++i) {
            objects.push_back({.mesh = i % 3 == 0 ? sphere : box,
                               .material = i % 2 == 0 ? green : render::MaterialId{},
                               .transform = {.translation = {static_cast<float>(i % 30) - 15.0f,
                                                             static_cast<float>(i / 30) - 15.0f, 0.0f},
                                             .scale = {i % 5 == 0 ? -1.0f : 1.0f, 1.0f, 1.0f}},
                               .tint = {1.0f, 1.0f, i % 7 == 0 ? 0.2f : 1.0f, 1.0f}});
        }
        return objects;
    }
};

} // namespace

TEST_CASE_FIXTURE(StaticGroupsFixture, "A static group looks like the same objects in the frame") {
    begin_frame();
    for (const render::Object& object : wall()) {
        frame.add(object);
    }
    const std::array cameras{camera, render::Camera{.position = {9.0f, 3.0f, 4.0f}}};
    const std::vector<Rgba8Image> expected = draw(cameras);

    begin_frame();
    frame.add(must(assets.add_static_group(wall())));
    const std::vector<Rgba8Image> actual = draw(cameras);
    for (std::size_t i = 0; i < cameras.size(); ++i) {
        CHECK(bytee::tests::compare(actual[i], expected[i], 0).mismatched_pixels == 0);
    }
}

TEST_CASE_FIXTURE(StaticGroupsFixture, "Static and moving objects of one mesh appear together") {
    begin_frame();
    const std::array left{
        render::Object{.mesh = box, .material = green, .transform = {.translation = {-1.0f, 0.0f, 0.0f}}}};
    const std::array middle{render::Object{.mesh = box, .material = green}};
    frame.add(must(assets.add_static_group(left)));
    frame.add(must(assets.add_static_group(middle)));
    frame.add({.mesh = box, .material = green, .transform = {.translation = {1.0f, 0.0f, 0.0f}}});
    const Rgba8Image image = draw(camera);
    for (const std::uint32_t x : {23u, 32u, 41u}) {
        CHECK(image.at(x, 32).g > 2 * image.at(x, 32).r);
    }
}

TEST_CASE_FIXTURE(StaticGroupsFixture, "Removed groups, meshes and materials") {
    const std::array objects{render::Object{.mesh = box, .material = green}};
    const render::StaticGroupId group = must(assets.add_static_group(objects));
    const auto picture = [&] {
        begin_frame();
        frame.add(group);
        return center(draw(camera));
    };
    begin_frame();
    const Rgba8 nothing = center(draw(camera));
    const Rgba8 lit_green = picture();
    CHECK(lit_green.g > 2 * lit_green.r);

    // The group's material becomes grey, and stays so when new materials come.
    assets.remove(green);
    const render::MaterialId red = must(assets.add_material({.base_color = {1.0f, 0.0f, 0.0f}}));
    const Rgba8 grey = picture();
    CHECK(grey.r == grey.g);

    SUBCASE("without its mesh it draws nothing") {
        assets.remove(box);
        CHECK(picture() == nothing);
    }
    SUBCASE("a removed group is not drawn, and gives its materials back") {
        assets.remove(group);
        CHECK(picture() == nothing);
        begin_frame();
        frame.add({.mesh = box, .material = red});
        CHECK(center(draw(camera)).r > 100);
    }
}

TEST_CASE_FIXTURE(StaticGroupsFixture, "Groups that make no sense are refused") {
    CHECK_FALSE(assets.add_static_group({}).has_value());
    const std::array no_mesh{render::Object{}};
    CHECK_FALSE(assets.add_static_group(no_mesh).has_value());
    const std::array removed_material{render::Object{.mesh = box, .material = green}};
    CHECK(assets.add_static_group(removed_material).has_value());
    assets.remove(green);
    CHECK_FALSE(assets.add_static_group(removed_material).has_value());
    const std::array not_finite{render::Object{
        .mesh = box, .transform = {.translation = {std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f}}}};
    CHECK_FALSE(assets.add_static_group(not_finite).has_value());
}
