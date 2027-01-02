#include "gpu_types.hpp"
#include "mesh_data.hpp"

#include <bytee/render/mesh.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace math = bytee::math;
namespace render = bytee::render;
namespace detail = bytee::render::detail;

namespace {

// Every triangle has an area and faces the way its vertices' normals say.
void check_winding(const render::MeshData& mesh) {
    REQUIRE(mesh.indices.size() % 3 == 0);
    for (std::size_t i = 0; i < mesh.indices.size(); i += 3) {
        const render::Vertex& a = mesh.vertices[mesh.indices[i]];
        const render::Vertex& b = mesh.vertices[mesh.indices[i + 1]];
        const render::Vertex& c = mesh.vertices[mesh.indices[i + 2]];
        const math::Vec3 face = math::cross(b.position - a.position, c.position - a.position);
        REQUIRE(math::length(face) > 0.0f);
        REQUIRE(math::dot(face, a.normal + b.normal + c.normal) > 0.0f);
    }
}

math::Vec3 unpack_normal(std::uint32_t packed) { // as shaders/packing.glsl does
    const auto part = [](std::uint32_t bits) {
        return static_cast<float>(static_cast<std::int16_t>(bits & 0xFFFFu)) / 32767.0f;
    };
    math::Vec3 n{part(packed), part(packed >> 16), 0.0f};
    n.z = 1.0f - std::abs(n.x) - std::abs(n.y);
    if (n.z < 0.0f) {
        const float x = (1.0f - std::abs(n.y)) * (n.x >= 0.0f ? 1.0f : -1.0f);
        n.y = (1.0f - std::abs(n.x)) * (n.y >= 0.0f ? 1.0f : -1.0f);
        n.x = x;
    }
    return math::normalize(n);
}

} // namespace

TEST_CASE("Shapes face outwards and have the size asked for") {
    const render::MeshData box = render::make_box({1.0f, 2.0f, 3.0f});
    check_winding(box);
    for (const render::Vertex& vertex : box.vertices) {
        CHECK(math::abs(vertex.position) == math::Vec3{1.0f, 2.0f, 3.0f});
    }
    const render::MeshData sphere = render::make_sphere(2.0f, 8, 12);
    check_winding(sphere);
    for (const render::Vertex& vertex : sphere.vertices) {
        CHECK(math::length(vertex.position) == doctest::Approx(2.0f));
    }
    const render::MeshData plane = render::make_plane({1.0f, 2.0f});
    check_winding(plane);
    for (const render::Vertex& vertex : plane.vertices) {
        CHECK(vertex.normal == math::axis::y);
    }
}

TEST_CASE("Packed normals come back almost unchanged") {
    const render::MeshData sphere = render::make_sphere(1.0f, 24, 48); // directions all around, axes included
    for (const render::Vertex& vertex : sphere.vertices) {
        CHECK(math::distance(unpack_normal(detail::pack_direction(vertex.normal)), vertex.normal) < 1e-4f);
    }
}

TEST_CASE("Tangents follow the texture, also a mirrored one") {
    render::MeshData plane = render::make_plane({1.0f, 1.0f}); // U grows to the right (+X), V towards the viewer (+Z)
    for (const math::Vec4 tangent : detail::compute_tangents(plane)) {
        CHECK(math::approx_equal(tangent, {1.0f, 0.0f, 0.0f, 1.0f}));
    }
    for (render::Vertex& vertex : plane.vertices) {
        vertex.uv.x = 1.0f - vertex.uv.x;
    }
    for (const math::Vec4 tangent : detail::compute_tangents(plane)) {
        CHECK(math::approx_equal(tangent, {-1.0f, 0.0f, 0.0f, -1.0f}));
    }
    for (render::Vertex& vertex : plane.vertices) {
        vertex.uv = {};
    }
    for (const math::Vec4 tangent : detail::compute_tangents(plane)) { // nothing to follow: somewhere along the plane
        CHECK(math::length(math::Vec3{tangent.x, 0.0f, tangent.z}) == doctest::Approx(1.0f));
    }
}

TEST_CASE("Packed tangents keep their direction and sign") {
    const math::Vec3 direction = math::normalize(math::Vec3{1.0f, -2.0f, 0.5f});
    for (const float sign : {1.0f, -1.0f}) {
        const std::uint32_t packed = detail::pack_tangent(math::extend(direction, sign));
        CHECK(math::distance(unpack_normal(packed), direction) < 2e-4f);
        CHECK(((packed & 0x10000u) != 0) == (sign < 0.0f));
    }
}

TEST_CASE("Packed tints are clamped") {
    CHECK(detail::pack_tint({1.0f, 0.0f, 1.0f, 0.0f}) == 0x00FF00FFu);
    CHECK(detail::pack_tint({9.0f, -1.0f, 0.25f, 1.0f}) == 0xFF8000FFu);
}

TEST_CASE("The bounding sphere holds every point") {
    const std::array points{math::Vec3{1.0f, 0.0f, 0.0f}, math::Vec3{3.0f, 0.0f, 0.0f}, math::Vec3{2.0f, 1.0f, 0.0f}};
    const render::Sphere sphere = detail::bounding_sphere(points);
    for (const math::Vec3 point : points) {
        CHECK(math::distance(point, sphere.center) <= sphere.radius + 1e-5f);
    }
    CHECK(sphere.radius < 1.2f);

    const render::Sphere moved =
        render::transform_sphere({.translation = {0.0f, 5.0f, 0.0f}, .scale = {1.0f, -2.0f, 1.0f}},
                                 {.center = {0.0f, 1.0f, 0.0f}, .radius = 1.0f});
    CHECK(moved == render::Sphere{.center = {0.0f, 3.0f, 0.0f}, .radius = 2.0f});
}

TEST_CASE("Meshes that make no sense are refused") {
    render::MeshData mesh = render::make_plane({1.0f, 1.0f});
    CHECK(detail::validate(mesh).has_value());
    SUBCASE("no triangles") {
        mesh.indices.clear();
    }
    SUBCASE("half a triangle") {
        mesh.indices.pop_back();
    }
    SUBCASE("an index too large") {
        mesh.indices[2] = 4;
    }
    SUBCASE("a position that is not a number") {
        mesh.vertices[1].position.y = std::numeric_limits<float>::quiet_NaN();
    }
    SUBCASE("a UV that is not a number") {
        mesh.vertices[1].uv.x = std::numeric_limits<float>::infinity();
    }
    SUBCASE("too few tangents") {
        mesh.tangents.resize(1);
    }
    SUBCASE("a tangent without a direction") {
        mesh.tangents.assign(4, {1.0f, 0.0f, 0.0f, 1.0f});
        mesh.tangents[2] = {0.0f, 0.0f, 0.0f, 1.0f};
    }
    SUBCASE("too few skin vertices") {
        mesh.skin.resize(1);
    }
    SUBCASE("skin without weights") {
        mesh.skin.resize(4);
    }
    SUBCASE("no normal") {
        mesh.vertices[1].normal = {};
    }
    CHECK_FALSE(detail::validate(mesh).has_value());
}
