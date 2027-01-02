#include "skinning.hpp"

#include <bytee/math/quat.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <random>
#include <vector>

namespace math = bytee::math;
namespace render = bytee::render;
namespace detail = bytee::render::detail;

namespace {

// The naive model of shaders/skin.comp.
math::Vec3 skin(const render::SkinVertex& skin, math::Vec3 position, std::span<const math::Mat4> joints) {
    math::Vec3 result;
    float sum = 0.0f;
    for (std::size_t i = 0; i < 4; ++i) {
        result += math::transform_point(joints[skin.joints[i]], position) * skin.weights[i];
        sum += skin.weights[i];
    }
    return result / sum;
}

} // namespace

TEST_CASE("Bounds hold every vertex in any pose") {
    std::mt19937 engine{21}; // NOLINT: the same numbers every time
    std::uniform_real_distribution<float> number{-1.0f, 1.0f};
    constexpr std::uint16_t k_joints = 6;
    render::MeshData mesh = render::make_sphere(1.0f, 10, 14);
    for (render::Vertex& vertex : mesh.vertices) {
        vertex.position.y *= 5.0f;
        render::SkinVertex& skin = mesh.skin.emplace_back();
        for (std::size_t i = 0; i < 4; ++i) {
            skin.joints[i] = static_cast<std::uint16_t>(engine() % k_joints);
            skin.weights[i] = i == 0 ? 0.5f : math::max(number(engine), 0.0f);
        }
    }
    const detail::JointBounds bounds = detail::compute_joint_bounds(mesh);
    REQUIRE(bounds.size() <= k_joints);
    const auto random_transform = [&] {
        const math::Vec3 axis = math::normalize(math::Vec3{number(engine), number(engine), 1.1f});
        return math::to_mat4(
            math::Transform{.translation = math::Vec3{number(engine), number(engine), number(engine)} * 2.0f,
                            .rotation = math::from_axis_angle(axis, 3.0f * number(engine)),
                            .scale = {1.5f + number(engine), 1.0f, 1.0f}});
    };
    for (int pose = 0; pose < 200; ++pose) {
        std::vector<math::Mat4> joints;
        for (int joint = 0; joint < k_joints; ++joint) {
            joints.push_back(random_transform() * random_transform()); // two: together they also shear
        }
        const render::Sphere sphere = detail::posed_bounds(bounds, joints);
        for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
            const math::Vec3 position = skin(mesh.skin[i], mesh.vertices[i].position, joints);
            REQUIRE(math::distance(position, sphere.center) <= sphere.radius * 1.0001f + 1e-4f);
        }
    }
}

TEST_CASE("Bounds hold what a joint shears") {
    render::MeshData mesh = render::make_sphere(1.0f, 32, 64);
    mesh.skin.assign(mesh.vertices.size(), {.weights = {1.0f, 0.0f, 0.0f, 0.0f}});
    math::Mat4 shear;
    shear.columns[1].x = 1.0f; // right grows with up: longer along the diagonal than any column
    const render::Sphere sphere = detail::posed_bounds(detail::compute_joint_bounds(mesh), std::array{shear});
    for (const render::Vertex& vertex : mesh.vertices) {
        REQUIRE(math::distance(math::transform_point(shear, vertex.position), sphere.center) <= sphere.radius + 1e-4f);
    }
}

TEST_CASE("Joints that move nothing do not count") {
    render::MeshData mesh = render::make_plane({1.0f, 1.0f});
    mesh.skin.assign(4, {.joints = {2, 7, 0, 0}, .weights = {1.0f, 0.0f, 0.0f, 0.0f}});
    const detail::JointBounds bounds = detail::compute_joint_bounds(mesh);
    REQUIRE(bounds.size() == 3); // joint 7 has weight 0
    CHECK_FALSE(bounds[0].has_value());
    CHECK_FALSE(bounds[1].has_value());
    REQUIRE(bounds[2].has_value());
    CHECK(bounds[2]->radius == doctest::Approx(std::sqrt(2.0f)));
}

TEST_CASE("Packed weights sum to 1") {
    const std::array skin{render::SkinVertex{.joints = {1, 2, 3, 0}, .weights = {2.0f, 1.0f, 1.0f, 0.0f}}};
    const auto packed = detail::pack_skin(skin);
    CHECK(packed[0].weights[0] == doctest::Approx(32768).epsilon(1e-4));
    CHECK(packed[0].weights[0] + packed[0].weights[1] + packed[0].weights[2] == doctest::Approx(65535).epsilon(1e-4));
    CHECK(packed[0].joints[2] == 3);
}
