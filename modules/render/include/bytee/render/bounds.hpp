#pragma once

#include <bytee/math/transform.hpp>
#include <bytee/math/vec.hpp>

namespace bytee::render {

struct Sphere {
    math::Vec3 center;
    float radius = 0.0f;

    friend bool operator==(const Sphere&, const Sphere&) = default;
};

// A sphere around `sphere` moved by `transform`. Exact for uniform scale, larger than needed otherwise.
[[nodiscard]] constexpr Sphere transform_sphere(const math::Transform& transform, const Sphere& sphere) noexcept {
    const math::Vec3 scale = math::abs(transform.scale);
    return {.center = math::transform_point(transform, sphere.center),
            .radius = sphere.radius * math::max(scale.x, math::max(scale.y, scale.z))};
}

// From the lowest to the highest corner.
struct Box {
    math::Vec3 low;
    math::Vec3 high;
};

// The smallest box around `box` and `point`.
[[nodiscard]] constexpr Box including(const Box& box, math::Vec3 point) noexcept {
    return {.low = math::min(box.low, point), .high = math::max(box.high, point)};
}

} // namespace bytee::render
