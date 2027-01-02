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
    float vertical_fov = math::radians(60.0f); // between 0 and pi
    float z_near = 0.1f;                       // above 0; what is closer is not seen
    float exposure = 1.0f;                     // multiplies all light
    // The part of the light the lens scatters, from 0 to 1: bright things glow. 0.05 is subtle, 0.2 a dream; 0 costs
    // nothing.
    float bloom = 0.0f;
    // How much darker corners and creases are, where less of the sky's light arrives, from 0 to 1. 1 is what is right;
    // 0 costs nothing. The light of the sun and of lamps is not touched: that has shadows.
    float ambient_occlusion = 0.0f;
    float occlusion_radius = 1.0f; // world units: what is farther away does not darken a place
};

// From the camera to places of its picture: `forward + x * right + y * up`, x and y from -1 (left, bottom) to 1. Times
// a distance along the line of sight, and from camera.position, that is where in the world something is.
struct CameraRays {
    math::Vec3 forward;
    math::Vec3 right;
    math::Vec3 up;
};

// `aspect`: width / height of the picture.
[[nodiscard]] CameraRays camera_rays(const Camera& camera, float aspect) noexcept;

// `target` is not at `position` nor straight above or below it (asserted).
[[nodiscard]] Camera camera_looking_at(math::Vec3 position, math::Vec3 target) noexcept;

// `aspect`: width / height of the picture. World space to clip space, +Y up. Depth is reversed:
// 1 at z_near, and towards 0 the farther away.
[[nodiscard]] math::Mat4 view_projection(const Camera& camera, float aspect) noexcept;

} // namespace bytee::render
