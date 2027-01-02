#include "props.hpp"

#include <bytee/math/scalar.hpp>
#include <bytee/math/vec.hpp>

#include <cmath>

namespace math = bytee::math;
namespace render = bytee::render;

namespace {

// The middle of the trunk; `up` from 0 (ground) to 1 (crown).
math::Vec3 trunk_at(float up) noexcept {
    return {1.0f * up * up, k_palm_height * up, 0.0f};
}

// A leaf: narrow blades on both sides of a rib that rises and then hangs down.
void add_palm_leaf(render::MeshData& mesh, float around, float length, float rise) {
    constexpr int k_blades = 30; // per side
    const math::Vec3 outwards{std::cos(around), 0.0f, std::sin(around)};
    const math::Vec3 sideways{-outwards.z, 0.0f, outwards.x};
    const auto rib_at = [&](float along) {
        return trunk_at(1.0f) + outwards * (length * along * (1.0f - 0.25f * along * along)) +
               math::axis::y * (length * (rise * along - 0.95f * along * along));
    };
    for (int i = 0; i < k_blades; ++i) {
        const float along = (static_cast<float>(i) + 0.6f) / static_cast<float>(k_blades);
        const float next = along + 0.62f / static_cast<float>(k_blades);
        const float reach = length * 0.27f * std::sqrt(std::sin(math::k_pi * math::min(0.12f + along * 0.86f, 1.0f)));
        for (const float side : {-1.0f, 1.0f}) {
            const auto first = static_cast<std::uint32_t>(mesh.vertices.size());
            const math::Vec3 tip =
                rib_at(along) + (sideways * side + outwards * 0.75f) * reach - math::axis::y * (reach * 0.45f);
            const math::Vec3 normal =
                math::normalize(math::axis::y + sideways * (side * 0.45f) + outwards * 0.3f * along);
            mesh.vertices.push_back({.position = rib_at(along - 0.01f), .normal = normal, .uv = {along, 0.6f}});
            mesh.vertices.push_back({.position = rib_at(next), .normal = normal, .uv = {along, 0.6f}});
            mesh.vertices.push_back({.position = tip, .normal = normal, .uv = {along, 0.0f}});
            mesh.indices.insert(mesh.indices.end(), {first, first + 1, first + 2});
        }
    }
}

} // namespace

render::MeshData make_palm_trunk() {
    constexpr std::uint32_t k_rings = 28;
    constexpr std::uint32_t k_sides = 12;
    render::MeshData mesh;
    for (std::uint32_t ring = 0; ring <= k_rings; ++ring) {
        const float up = static_cast<float>(ring) / static_cast<float>(k_rings);
        const float notch = ring % 2 == 0 ? 1.0f : 0.86f; // where old leaves were
        const float radius = (0.15f + 0.13f * std::exp(-9.0f * up)) * notch;
        for (std::uint32_t side = 0; side <= k_sides; ++side) {
            const float turn = static_cast<float>(side) / static_cast<float>(k_sides);
            const math::Vec3 outwards{std::cos(turn * math::k_two_pi), 0.0f, std::sin(turn * math::k_two_pi)};
            mesh.vertices.push_back(
                {.position = trunk_at(up) + outwards * radius, .normal = outwards, .uv = {turn, up * 8.0f}});
        }
    }
    for (std::uint32_t ring = 0; ring < k_rings; ++ring) {
        for (std::uint32_t side = 0; side < k_sides; ++side) {
            const std::uint32_t a = ring * (k_sides + 1) + side;
            const std::uint32_t b = a + k_sides + 1;
            mesh.indices.insert(mesh.indices.end(), {a, b, a + 1, a + 1, b, b + 1});
        }
    }
    return mesh;
}

render::MeshData make_palm_crown() {
    render::MeshData mesh;
    for (int i = 0; i < 15; ++i) {
        const auto leaf = static_cast<float>(i);
        add_palm_leaf(mesh, leaf * 2.4f, 2.7f + 0.4f * std::sin(leaf * 1.9f), 0.2f + 0.85f * (leaf / 14.0f));
    }
    return mesh;
}

render::MeshData make_rock(std::uint32_t seed) {
    render::MeshData mesh = render::make_sphere(1.0f, 14, 20);
    const float shift = static_cast<float>(seed) * 3.7f;
    for (render::Vertex& vertex : mesh.vertices) {
        const math::Vec3 p = vertex.position;
        const float size = 0.85f + 0.16f * std::sin(p.x * 2.3f + shift) * std::sin(p.y * 2.9f + shift * 1.3f) +
                           0.13f * std::sin(p.z * 3.1f - shift) + 0.06f * std::sin(p.x * 6.1f + p.z * 5.3f + shift);
        vertex.position = {p.x * size, std::tanh(p.y * 1.3f) * size * 0.8f, p.z * size}; // flatter above and below
    }
    // Every triangle flat: broken stone.
    render::MeshData broken;
    for (std::size_t i = 0; i < mesh.indices.size(); i += 3) {
        const math::Vec3 a = mesh.vertices[mesh.indices[i]].position;
        const math::Vec3 b = mesh.vertices[mesh.indices[i + 1]].position;
        const math::Vec3 c = mesh.vertices[mesh.indices[i + 2]].position;
        const math::Vec3 normal = math::normalize_or(math::cross(b - a, c - a), math::axis::y);
        for (const math::Vec3 corner : {a, b, c}) {
            broken.indices.push_back(static_cast<std::uint32_t>(broken.vertices.size()));
            const math::Vec3 smooth = math::normalize_or(corner, math::axis::y);
            broken.vertices.push_back({.position = corner, .normal = math::normalize(normal + smooth * 0.5f)});
        }
    }
    return broken;
}
