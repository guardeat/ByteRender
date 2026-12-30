// Meshes bent by joints.

#include "render_fixture.hpp"

#include <bytee/render/explain.hpp>

#include <array>
#include <vector>

namespace gpu = bytee::gpu;
namespace math = bytee::math;
namespace render = bytee::render;
using bytee::render::ProblemKind;
using bytee::render::Visibility;
using bytee::render::tests::RenderFixture;
using bytee::render::tests::Rgba8Image;

namespace {

// A pole of two boxes on top of each other: the lower one moves with joint 0, the upper one with joint 1.
render::MeshData make_pole() {
    render::MeshData pole;
    for (const std::uint16_t joint : {std::uint16_t{0}, std::uint16_t{1}}) {
        const render::MeshData box = render::make_box({0.25f, 0.5f, 0.25f});
        const auto first = static_cast<std::uint32_t>(pole.vertices.size());
        for (render::Vertex vertex : box.vertices) {
            vertex.position.y += joint == 0 ? -0.5f : 0.5f;
            pole.vertices.push_back(vertex);
            pole.skin.push_back({.joints = {joint, 0, 0, 0}, .weights = {1.0f, 0.0f, 0.0f, 0.0f}});
        }
        for (const std::uint32_t index : box.indices) {
            pole.indices.push_back(first + index);
        }
    }
    return pole;
}

struct SkinningFixture : RenderFixture {
    render::MeshId pole = must(assets.add_mesh(make_pole()));
    render::Camera camera{.position = {0.0f, 0.0f, 4.0f}};
    std::array<math::Mat4, 2> bent{};

    SkinningFixture() {
        // The upper half falls to the right.
        bent[1] = math::to_mat4(math::from_axis_angle(math::axis::z, -math::k_half_pi));
        begin_frame();
    }
    void begin_frame() {
        frame.clear();
        frame.background = {};
        frame.sun = render::Sun{.direction = {0.0f, -0.5f, -1.0f}};
    }
    static bool is_lit(const Rgba8Image& image, std::uint32_t x, std::uint32_t y) { return image.at(x, y).g > 40; }
};

} // namespace

TEST_CASE_FIXTURE(SkinningFixture, "A pose bends the mesh, the rest pose does not") {
    const std::array<math::Mat4, 2> rest{};
    frame.add({.mesh = pole}, rest);
    const Rgba8Image straight = draw(camera);
    CHECK(is_lit(straight, 32, 40));
    CHECK(is_lit(straight, 32, 22));
    CHECK_FALSE(is_lit(straight, 42, 32));

    begin_frame();
    frame.add({.mesh = pole}); // without a pose: the same picture
    CHECK(bytee::tests::compare(draw(camera), straight, 1).mismatched_pixels == 0);

    begin_frame();
    frame.add({.mesh = pole}, bent);
    const Rgba8Image fallen = draw(camera);
    CHECK(is_lit(fallen, 32, 40));
    CHECK_FALSE(is_lit(fallen, 32, 22));
    CHECK(is_lit(fallen, 42, 32));
}

TEST_CASE_FIXTURE(SkinningFixture, "Normals turn with the joints") {
    // Light from above only. Upright, the pole's front gets none; bent back towards the light it does.
    frame.sun->direction = {0.0f, -1.0f, -0.02f};
    std::array<math::Mat4, 2> pose{};
    frame.add({.mesh = pole}, pose);
    const auto upright = draw(camera).at(32, 24);
    pose[1] = math::to_mat4(math::from_axis_angle(math::axis::x, -1.0f));
    begin_frame();
    frame.sun->direction = {0.0f, -1.0f, -0.02f};
    frame.add({.mesh = pole}, pose);
    const auto leaning = draw(camera).at(32, 26);
    CHECK(leaning.g > upright.g + 50);
}

TEST_CASE_FIXTURE(SkinningFixture, "Many characters, each in its own pose and place") {
    const std::array<math::Mat4, 2> rest{};
    frame.add({.mesh = pole, .transform = {.translation = {-1.4f, 0.0f, 0.0f}}, .tag = 1}, rest);
    frame.add({.mesh = pole, .transform = {.translation = {0.6f, 0.0f, 0.0f}}, .tag = 2}, bent);
    frame.add({.mesh = pole, .transform = {.translation = {50.0f, 0.0f, 0.0f}}, .tag = 3}, bent); // not seen
    frame.add({.mesh = must(assets.add_mesh(render::make_box({0.2f, 0.2f, 0.2f}))),
               .transform = {.translation = {-0.4f, 0.0f, 0.0f}}});
    const std::array cameras{camera, camera};
    for (const Rgba8Image& image : draw(cameras)) {
        CHECK(is_lit(image, 12, 22));
        CHECK(is_lit(image, 26, 32));
        CHECK_FALSE(is_lit(image, 40, 22));
        CHECK(is_lit(image, 50, 32));
    }
    CHECK(renderer.report().views[0].objects == 3);
    CHECK(render::explain(assets, frame, camera, {.width = k_size, .height = k_size}, 2) == Visibility::Visible);
    CHECK(render::explain(assets, frame, camera, {.width = k_size, .height = k_size}, 3) == Visibility::OutsideView);
}

TEST_CASE_FIXTURE(SkinningFixture, "A character is culled where its pose puts it, not where its mesh lies") {
    const math::Mat4 far_away = math::translation_matrix({0.0f, 0.0f, -10.0f});
    const std::array pose{far_away, far_away};
    frame.add({.mesh = pole, .transform = {.translation = {0.0f, 0.0f, 10.0f}}}, pose); // mesh behind, pose in front
    CHECK(is_lit(draw(camera), 32, 40));
}

TEST_CASE_FIXTURE(SkinningFixture, "Poses that do not fit are reported") {
    frame.add({.mesh = pole, .tag = 8}, std::span{bent}.first(1));
    static_cast<void>(draw(camera));
    REQUIRE(renderer.report().problems.size() == 1);
    CHECK(renderer.report().problems[0].kind == ProblemKind::WrongJointCount);
    CHECK(renderer.report().problems[0].first_tag == 8);
    CHECK(render::explain(assets, frame, camera, {.width = k_size, .height = k_size}, 8) ==
          Visibility::WrongJointCount);
}

TEST_CASE_FIXTURE(SkinningFixture, "The buffer of skinned vertices grows with the crowd") {
    const render::MeshId ball = [this] {
        render::MeshData mesh = render::make_sphere(0.3f, 32, 64);
        mesh.skin.assign(mesh.vertices.size(), {.weights = {1.0f, 0.0f, 0.0f, 0.0f}});
        return must(assets.add_mesh(mesh));
    }();
    for (const int count : {1, 30, 5}) {
        begin_frame();
        for (int i = 0; i < count; ++i) {
            const std::array pose{math::translation_matrix({static_cast<float>(i % 6) * 0.5f - 1.0f, 0.0f, 0.0f})};
            frame.add({.mesh = ball}, pose);
        }
        const Rgba8Image image = draw(camera);
        CHECK(is_lit(image, 18, 32));
        CHECK(is_lit(image, 46, 32) == (count > 1));
    }
}
