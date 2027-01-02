#include "land.hpp"

#include <bytee/math/scalar.hpp>

#include <cmath>
#include <cstdint>

namespace math = bytee::math;
namespace render = bytee::render;

float land_height_at(math::Vec2 place) noexcept {
    const float inland = 1.0f - math::length(math::Vec2{place.x / 66.0f, place.y / 56.0f}) +
                         0.06f * std::sin(place.x * 0.09f + 1.0f) +
                         0.05f * std::sin(place.y * 0.11f - place.x * 0.05f); // 0 about at the shore
    const float hills = std::sin(place.x * 0.10f + 0.5f) * std::sin(place.y * 0.12f + 1.7f) +
                        0.5f * std::sin(place.x * 0.21f - place.y * 0.17f);
    return math::max(inland * 7.0f, -12.0f) + 1.3f * math::smoothstep(0.15f, 0.6f, inland) * hills;
}

render::MeshData make_land() {
    constexpr float k_step = 0.1f; // to find out how steep it is
    render::MeshData mesh = render::make_plane({130.0f, 130.0f}, 320);
    for (render::Vertex& vertex : mesh.vertices) {
        const math::Vec2 place{vertex.position.x, vertex.position.z};
        vertex.position.y = land_height_at(place);
        const float along_x = land_height_at(place + math::Vec2{k_step, 0.0f}) - vertex.position.y;
        const float along_z = land_height_at(place + math::Vec2{0.0f, k_step}) - vertex.position.y;
        vertex.normal = math::normalize(math::Vec3{-along_x, k_step, -along_z});
    }
    return mesh;
}
