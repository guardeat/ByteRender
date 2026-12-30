#pragma once

#include <bytee/math/mat.hpp>
#include <bytee/math/quat.hpp>
#include <bytee/math/scalar.hpp>
#include <bytee/math/vec.hpp>

namespace bytee::render {

// From where and how wide the world is seen. Looks along -Z of its rotation, +Y up. There is no far plane.
struct Camera {
    math::Vec3 position;
    math::Quat rotation;
    float vertical_fov = math::radians(60.0f);
    float z_near = 0.1f;
    float exposure = 1.0f; // multiplies all light
};

// `target` is not at `position` nor straight above or below it (asserted).
[[nodiscard]] Camera camera_looking_at(math::Vec3 position, math::Vec3 target) noexcept;

// `aspect`: width / height of the picture. World space to clip space.
[[nodiscard]] math::Mat4 view_projection(const Camera& camera, float aspect) noexcept;

} // namespace bytee::render
