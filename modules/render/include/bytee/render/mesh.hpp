#pragma once

#include <bytee/math/vec.hpp>

#include <array>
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

// Which joints of a skeleton move a vertex, and how much each. Weights are not negative; their sum is made 1.
struct SkinVertex {
    std::array<std::uint16_t, 4> joints{};
    std::array<float, 4> weights{};
};

// What Assets::add_mesh() reads; nothing is kept. Triangles are counter-clockwise seen from outside.
struct MeshDesc {
    std::span<const Vertex> vertices;
    std::span<const std::uint32_t> indices; // three per triangle
    // One per vertex, or none: they are then computed from the UVs. xyz: where U grows; w: 1, or -1 where the texture
    // is mirrored. Only normal maps need them.
    std::span<const math::Vec4> tangents;
    std::span<const SkinVertex> skin; // one per vertex, or none: the mesh cannot be posed
    std::string_view debug_name;
};

// A mesh in memory, for code that makes or loads one. Usable wherever a MeshDesc is asked for.
struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<math::Vec4> tangents; // may be empty
    std::vector<SkinVertex> skin;     // may be empty

    operator MeshDesc() const noexcept {
        return {.vertices = vertices, .indices = indices, .tangents = tangents, .skin = skin};
    } // NOLINT: on purpose
};

// Shapes around the origin. Each covers the whole texture once (a box: once per face).
[[nodiscard]] MeshData make_box(math::Vec3 half_size);
[[nodiscard]] MeshData make_sphere(float radius, std::uint32_t rings = 16, std::uint32_t segments = 32);
// Facing up (+Y). `cells`: squares per side; more than one is for surfaces that bend it (Surface).
[[nodiscard]] MeshData make_plane(math::Vec2 half_size, std::uint32_t cells = 1);

} // namespace bytee::render
