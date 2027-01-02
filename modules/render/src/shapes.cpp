#include <bytee/core/assert.hpp>
#include <bytee/math/scalar.hpp>
#include <bytee/render/mesh.hpp>

#include <array>
#include <cmath>

namespace bytee::render {

namespace {

// A rectangle around `center`; `right` and `up` lead from there to its edges, `right` x `up` out of its front.
void add_quad(MeshData& mesh, math::Vec3 center, math::Vec3 right, math::Vec3 up) {
    const auto first = static_cast<std::uint32_t>(mesh.vertices.size());
    const math::Vec3 normal = math::normalize(math::cross(right, up));
    mesh.vertices.push_back({center - right - up, normal, {0.0f, 1.0f}});
    mesh.vertices.push_back({center + right - up, normal, {1.0f, 1.0f}});
    mesh.vertices.push_back({center + right + up, normal, {1.0f, 0.0f}});
    mesh.vertices.push_back({center - right + up, normal, {0.0f, 0.0f}});
    for (const std::uint32_t corner : {0u, 1u, 2u, 0u, 2u, 3u}) {
        mesh.indices.push_back(first + corner);
    }
}

} // namespace

MeshData make_box(math::Vec3 half_size) {
    BYTEE_ASSERT(half_size.x > 0.0f && half_size.y > 0.0f && half_size.z > 0.0f, "make_box: a side is not positive");
    const math::Vec3 x = math::axis::x * half_size.x;
    const math::Vec3 y = math::axis::y * half_size.y;
    const math::Vec3 z = math::axis::z * half_size.z;
    MeshData mesh;
    mesh.vertices.reserve(24);
    mesh.indices.reserve(36);
    add_quad(mesh, z, x, y);
    add_quad(mesh, -z, -x, y);
    add_quad(mesh, x, -z, y);
    add_quad(mesh, -x, z, y);
    add_quad(mesh, y, x, -z);
    add_quad(mesh, -y, x, z);
    return mesh;
}

MeshData make_plane(math::Vec2 half_size, std::uint32_t cells) {
    BYTEE_ASSERT(half_size.x > 0.0f && half_size.y > 0.0f && cells > 0, "make_plane: a side is not positive");
    MeshData mesh;
    const std::uint32_t row = cells + 1;
    mesh.vertices.reserve(std::size_t{row} * row);
    mesh.indices.reserve(std::size_t{cells} * cells * 6);
    for (std::uint32_t z = 0; z <= cells; ++z) {
        for (std::uint32_t x = 0; x <= cells; ++x) {
            const math::Vec2 uv{static_cast<float>(x) / static_cast<float>(cells),
                                static_cast<float>(z) / static_cast<float>(cells)};
            mesh.vertices.push_back(
                {.position = {(uv.x * 2.0f - 1.0f) * half_size.x, 0.0f, (uv.y * 2.0f - 1.0f) * half_size.y},
                 .normal = math::axis::y,
                 .uv = uv});
        }
    }
    for (std::uint32_t z = 0; z < cells; ++z) {
        for (std::uint32_t x = 0; x < cells; ++x) {
            const std::uint32_t far_left = z * row + x;
            const std::uint32_t near_left = far_left + row;
            for (const std::uint32_t index :
                 {near_left, near_left + 1, far_left + 1, near_left, far_left + 1, far_left}) {
                mesh.indices.push_back(index);
            }
        }
    }
    return mesh;
}

MeshData make_sphere(float radius, std::uint32_t rings, std::uint32_t segments) {
    BYTEE_ASSERT(radius > 0.0f && rings >= 2 && segments >= 3, "make_sphere: {} rings of {} segments, radius {}", rings,
                 segments, radius);
    MeshData mesh;
    mesh.vertices.reserve(std::size_t{rings + 1} * (segments + 1));
    mesh.indices.reserve(std::size_t{rings - 1} * segments * 6);
    for (std::uint32_t ring = 0; ring <= rings; ++ring) { // from the top; the first and last are the poles
        const float v = static_cast<float>(ring) / static_cast<float>(rings);
        const float polar = v * math::k_pi;
        for (std::uint32_t segment = 0; segment <= segments; ++segment) { // the last one repeats the first with u = 1
            const float u = static_cast<float>(segment) / static_cast<float>(segments);
            const float around = u * math::k_two_pi;
            const math::Vec3 normal{std::sin(polar) * std::sin(around), std::cos(polar),
                                    std::sin(polar) * std::cos(around)};
            mesh.vertices.push_back({normal * radius, normal, {u, v}});
        }
    }
    const std::uint32_t row = segments + 1;
    for (std::uint32_t ring = 0; ring < rings; ++ring) {
        for (std::uint32_t segment = 0; segment < segments; ++segment) {
            const std::uint32_t top = ring * row + segment;
            const std::uint32_t bottom = top + row;
            if (ring > 0) { // the upper triangle has no area at the top pole
                for (const std::uint32_t index : {top, bottom + 1, top + 1}) {
                    mesh.indices.push_back(index);
                }
            }
            if (ring + 1 < rings) {
                for (const std::uint32_t index : {top, bottom, bottom + 1}) {
                    mesh.indices.push_back(index);
                }
            }
        }
    }
    return mesh;
}

} // namespace bytee::render
