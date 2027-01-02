#pragma once

#include <bytee/math/scalar.hpp>
#include <bytee/math/vec.hpp>
#include <bytee/render/bounds.hpp>
#include <bytee/render/camera.hpp>

#include <cstdint>
#include <limits>

namespace bytee::render::detail {

// The part of the world a picture shows, in the coordinates of whoever looks: `across` its line of sight and `depth`
// along it. Pyramids (cameras) and boxes (light) are the same formula.
struct CullVolume {
    // Inside: scale * |across| <= slope * depth + offset. (scale, slope) has length 1, so distances stay distances.
    struct Edge {
        float scale = 1.0f;
        float slope = 0.0f;
        float offset = 0.0f;
    };

    math::Vec3 origin;
    math::Vec3 right;
    math::Vec3 up;
    math::Vec3 forward;
    Edge sides;
    Edge top_and_bottom;
    float near_depth = 0.0f;
    float far_depth = std::numeric_limits<float>::infinity();
    // Spheres with a smaller radius cover less than a pixel. The sum of both parts.
    float min_radius = 0.0f;
    float min_radius_per_depth = 0.0f;
    bool shows_transparent = true; // no: light passes through it
};

// Around the same things, if each of them may move by `offset`.
[[nodiscard]] constexpr Sphere widened(Sphere sphere, float offset) noexcept {
    sphere.radius += offset;
    return sphere;
}

[[nodiscard]] CullVolume camera_volume(const Camera& camera, float aspect, std::uint32_t height_in_pixels) noexcept;

// `a && b` without a branch: those the processor cannot foresee cost more than the tests themselves.
[[nodiscard]] constexpr bool both(bool a, bool b) noexcept {
    return (static_cast<unsigned>(a) & static_cast<unsigned>(b)) != 0;
}

// How a sphere lies in a volume. Every test is false for numbers that are not finite.
struct SphereTest {
    bool in_front = false; // between near and far
    bool in_view = false;  // between the sides, in front or behind
    bool large_enough = false;

    [[nodiscard]] constexpr bool visible() const noexcept { return both(both(in_front, in_view), large_enough); }
};

// A sphere may count as in view although it only comes close, never the other way around.
[[nodiscard]] constexpr SphereTest test_sphere(const CullVolume& volume, const Sphere& sphere) noexcept {
    const math::Vec3 to_center = sphere.center - volume.origin;
    const float depth = math::dot(to_center, volume.forward);
    const float across = math::abs(math::dot(to_center, volume.right));
    const float above = math::abs(math::dot(to_center, volume.up));
    const auto within = [&](const CullVolume::Edge& edge, float distance) {
        return edge.scale * distance - edge.slope * depth <= edge.offset + sphere.radius;
    };
    return {.in_front = both(depth + sphere.radius >= volume.near_depth, depth - sphere.radius <= volume.far_depth),
            .in_view = both(within(volume.sides, across), within(volume.top_and_bottom, above)),
            .large_enough = sphere.radius >= volume.min_radius + depth * volume.min_radius_per_depth};
}

} // namespace bytee::render::detail
