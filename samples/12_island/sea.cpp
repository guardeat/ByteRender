#include "sea.hpp"

#include "land.hpp"

#include <bytee/math/scalar.hpp>

#include <array>
#include <cmath>

namespace math = bytee::math;
namespace render = bytee::render;

namespace {

// Where the waves move the water that is at `rest` in a calm sea: waves_at() in waves.glsl once more.
math::Vec3 wave_offset_at(math::Vec2 rest, float time) noexcept {
    constexpr std::array k_directions{math::Vec2{0.8f, 0.6f}, math::Vec2{0.515f, 0.857f}, math::Vec2{0.985f, 0.174f},
                                      math::Vec2{0.26f, 0.966f}, math::Vec2{0.94f, -0.342f}};
    math::Vec3 offset;
    float height = k_wave_size.x * math::lerp(0.12f, 1.0f, math::smoothstep(-0.3f, 4.0f, -land_height_at(rest)));
    float turns = math::k_two_pi / k_wave_size.y;
    for (const math::Vec2 direction : k_directions) {
        const float phase = math::dot(direction, rest) * turns - time * k_wave_size.z * std::sqrt(9.81f * turns);
        offset += height * math::Vec3{direction.x * std::cos(phase), std::sin(phase), direction.y * std::cos(phase)};
        height *= 0.58f;
        turns *= 1.63f;
    }
    return offset;
}

} // namespace

render::MeshData make_sea() {
    render::MeshData mesh = render::make_plane({1.0f, 1.0f}, 640);
    const auto place = [](float along) { return 35.0f * along + 2000.0f * std::pow(along, 7.0f); };
    for (render::Vertex& vertex : mesh.vertices) {
        vertex.position.x = place(vertex.position.x);
        vertex.position.z = place(vertex.position.z);
    }
    return mesh;
}

// Waves move water sideways, too: first find out which water is there now. Every round comes closer.
float sea_height_at(math::Vec2 place, float time) noexcept {
    math::Vec2 rest = place;
    for (int round = 0; round < 3; ++round) {
        const math::Vec3 offset = wave_offset_at(rest, time);
        rest = place - math::Vec2{offset.x, offset.z};
    }
    return wave_offset_at(rest, time).y;
}
