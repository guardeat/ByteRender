#include "culling.hpp"

#include <cmath>

namespace bytee::render::detail {

namespace {

CullVolume::Edge edge_through_origin(float tangent) noexcept {
    const float scale = 1.0f / std::sqrt(1.0f + tangent * tangent);
    return {.scale = scale, .slope = tangent * scale};
}

} // namespace

CullVolume camera_volume(const Camera& camera, float aspect, std::uint32_t height_in_pixels) noexcept {
    const float tangent = std::tan(camera.vertical_fov * 0.5f);
    return {.origin = camera.position,
            .right = camera.rotation * math::axis::x,
            .up = camera.rotation * math::axis::y,
            .forward = camera.rotation * -math::axis::z,
            .sides = edge_through_origin(tangent * aspect),
            .top_and_bottom = edge_through_origin(tangent),
            .near_depth = camera.z_near,
            .min_radius_per_depth = tangent / static_cast<float>(height_in_pixels)};
}

} // namespace bytee::render::detail
