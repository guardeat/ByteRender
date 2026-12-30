#include <bytee/math/projection.hpp>
#include <bytee/render/camera.hpp>

namespace bytee::render {

Camera camera_looking_at(math::Vec3 position, math::Vec3 target) noexcept {
    return {.position = position, .rotation = math::look_rotation(target - position)};
}

math::Mat4 view_projection(const Camera& camera, float aspect) noexcept {
    const math::Mat4 view =
        math::look_to(camera.position, camera.rotation * -math::axis::z, camera.rotation * math::axis::y);
    return math::perspective_reverse_z(camera.vertical_fov, aspect, camera.z_near) * view;
}

} // namespace bytee::render
