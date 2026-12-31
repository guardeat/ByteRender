// Meshes as glTF has them, and matrices that no Transform can express. No GPU.

#include "gltf_file.hpp"
#include "gltf_mesh.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <cstring>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace math = bytee::math;
namespace render = bytee::render;
namespace detail = bytee::render::gltf::detail;

namespace {

// Four corners of a unit square, then the numbers 0, 1, 2, 3 as 16 bit indices.
std::vector<std::byte> square_bytes() {
    const std::vector<math::Vec3> corners{{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}};
    const std::vector<std::uint16_t> indices{0, 1, 2, 3};
    std::vector<std::byte> bytes(56);
    std::memcpy(bytes.data(), corners.data(), 48);
    std::memcpy(bytes.data() + 48, indices.data(), 8);
    return bytes;
}

std::string to_base64(std::span<const std::byte> bytes) {
    constexpr std::string_view k_digits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string text;
    for (std::size_t i = 0; i < bytes.size(); i += 3) {
        std::uint32_t group = 0;
        for (std::size_t j = 0; j < 3; ++j) {
            group = group << 8 | (i + j < bytes.size() ? std::to_integer<std::uint32_t>(bytes[i + j]) : 0u);
        }
        for (std::size_t j = 0; j < 4; ++j) {
            text += i + j > bytes.size() ? '=' : k_digits[group >> (18 - 6 * j) & 63];
        }
    }
    return text;
}

// A file with one primitive of the given mode.
detail::GltfFile square(int mode) {
    const std::string json = std::format(
        R"({{"asset":{{"version":"2.0"}},"buffers":[{{"byteLength":56,"uri":"data:application/octet-stream;base64,{}"}}],
            "bufferViews":[{{"buffer":0,"byteLength":48}},{{"buffer":0,"byteOffset":48,"byteLength":8}}],
            "accessors":[{{"bufferView":0,"componentType":5126,"count":4,"type":"VEC3"}},
                         {{"bufferView":1,"componentType":5123,"count":4,"type":"SCALAR"}}],
            "meshes":[{{"primitives":[{{"attributes":{{"POSITION":0}},"indices":1,"mode":{}}}]}}]}})",
        to_base64(square_bytes()), mode);
    auto file = detail::GltfFile::parse(std::as_bytes(std::span{json}));
    REQUIRE_MESSAGE(file.has_value(), (file ? std::string{} : std::string{file.error().message()}));
    return std::move(*file);
}

render::MeshData read(const detail::GltfFile& file, std::vector<std::string>& left_out) {
    auto mesh = detail::read_mesh(file.data().meshes[0].primitives[0], 0, left_out);
    REQUIRE(mesh.has_value());
    return std::move(*mesh);
}

math::Vec3 normal_of(const render::MeshData& mesh, std::size_t triangle) {
    const auto corner = [&](std::size_t i) { return mesh.vertices[mesh.indices[triangle * 3 + i]].position; };
    return math::normalize(math::cross(corner(1) - corner(0), corner(2) - corner(0)));
}

} // namespace

TEST_CASE("Strips keep the side of their triangles; meshes without normals are flat") {
    std::vector<std::string> left_out;
    const render::MeshData strip = read(square(5), left_out);
    REQUIRE(strip.indices.size() == 6);
    for (std::size_t i = 0; i < 2; ++i) {
        CHECK(normal_of(strip, i) == math::Vec3{0.0f, 0.0f, 1.0f});
    }
    CHECK(strip.vertices.size() == 6); // each triangle has its own
    for (const render::Vertex& vertex : strip.vertices) {
        CHECK(vertex.normal == math::Vec3{0.0f, 0.0f, 1.0f});
    }
    CHECK(read(square(6), left_out).indices.size() == 6); // a fan
    CHECK(read(square(4), left_out).indices.size() == 3); // the fourth corner makes no triangle
    CHECK(left_out.empty());
}

TEST_CASE("Points and lines are left out, which is said once") {
    std::vector<std::string> left_out;
    CHECK(read(square(0), left_out).indices.empty());
    CHECK(read(square(1), left_out).indices.empty());
    CHECK(left_out.size() == 1);
}

TEST_CASE("Moving vertices keeps normals at right angles and triangles facing outwards") {
    const math::Mat4 shear{{math::Vec4{1.0f, 0.5f, 0.0f, 0.0f},
                            {0.0f, 2.0f, 0.0f, 0.0f},
                            {0.3f, 0.0f, 1.0f, 0.0f},
                            {5.0f, 0.0f, 0.0f, 1.0f}}};
    math::Mat4 mirrored = shear;
    mirrored.columns[0] = -mirrored.columns[0];
    for (const math::Mat4& matrix : {shear, mirrored}) {
        render::MeshData mesh = render::make_box({1.0f, 1.0f, 1.0f});
        detail::transform_mesh(mesh, matrix);
        for (std::size_t i = 0; i < mesh.indices.size() / 3; ++i) {
            const math::Vec3 normal = mesh.vertices[mesh.indices[i * 3]].normal;
            CHECK(math::distance(normal, normal_of(mesh, i)) < 1e-4f);
            CHECK(math::dot(normal, mesh.vertices[mesh.indices[i * 3]].position - math::Vec3{5.0f, 0.0f, 0.0f}) > 0.0f);
        }
    }
}

TEST_CASE("The box around a posed mesh is that of the pose") {
    render::MeshData mesh = render::make_box({1.0f, 1.0f, 1.0f});
    const render::Box still = detail::box_around(mesh, {});
    CHECK(still.low == math::Vec3{-1.0f, -1.0f, -1.0f});
    CHECK(still.high == math::Vec3{1.0f, 1.0f, 1.0f});
    mesh.skin.assign(mesh.vertices.size(), {.joints = {0, 1, 0, 0}, .weights = {1.0f, 1.0f, 0.0f, 0.0f}});
    const std::vector<math::Mat4> joints{math::Mat4{},
                                         math::to_mat4(math::Transform{.translation = {4.0f, 0.0f, 0.0f}})};
    CHECK(detail::box_around(mesh, joints).low == math::Vec3{1.0f, -1.0f, -1.0f}); // halfway
}
