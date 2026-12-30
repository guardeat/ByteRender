#pragma once

#include <bytee/math/vec.hpp>

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace bytee::render {

struct Vertex {
    math::Vec3 position;
    math::Vec3 normal{0.0f, 1.0f, 0.0f}; // unit length
    math::Vec2 uv;                       // (0, 0) is a texture's top left
};

// What Assets::add_mesh() reads; nothing is kept. Triangles are counter-clockwise seen from outside.
struct MeshDesc {
    std::span<const Vertex> vertices;
    std::span<const std::uint32_t> indices; // three per triangle
    std::string_view debug_name;
};

// A mesh in memory, for code that makes or loads one. Usable wherever a MeshDesc is asked for.
struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;

    operator MeshDesc() const noexcept { return {.vertices = vertices, .indices = indices}; } // NOLINT: on purpose
};

// Shapes around the origin. Each covers the whole texture once (a box: once per face).
[[nodiscard]] MeshData make_box(math::Vec3 half_size);
[[nodiscard]] MeshData make_sphere(float radius, std::uint32_t rings = 16, std::uint32_t segments = 32);
[[nodiscard]] MeshData make_plane(math::Vec2 half_size); // facing up (+Y)

} // namespace bytee::render
