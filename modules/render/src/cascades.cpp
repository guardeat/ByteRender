#include "cascades.hpp"

#include <bytee/render/bounds.hpp>

#include <cmath>

namespace bytee::render::detail {

namespace {

constexpr float k_logarithmic_part = 0.8f; // 0: equal slices, 1: logarithmic, with more detail near the camera
constexpr float k_blend_fraction = 0.1f;   // of a slice's depth
constexpr float k_border_texels = 4.0f;    // around the sphere: snapping, the filter's width and the normal offset

// The smallest sphere around what the camera sees between two distances: centered on the view axis, touching the near
// and far corners (or only the far ones, for wide and short slices).
Sphere slice_bounds(const Camera& camera, float aspect, float begin, float end) noexcept {
    const float half_height = std::tan(camera.vertical_fov * 0.5f);
    const float corner = half_height * half_height * (1.0f + aspect * aspect); // squared, at distance 1
    const float center = math::min(0.5f * (begin + end) * (1.0f + corner), end);
    const float radius = std::sqrt((end - center) * (end - center) + end * end * corner);
    return {.center = camera.position + camera.rotation * -math::axis::z * center, .radius = radius};
}

float slice_end(float z_near, float distance, std::uint32_t index) noexcept {
    const float part = static_cast<float>(index + 1) / static_cast<float>(k_cascade_count);
    const float logarithmic = z_near * std::pow(distance / z_near, part);
    const float equal = math::lerp(z_near, distance, part);
    return math::lerp(equal, logarithmic, k_logarithmic_part);
}

float snap(float value, float step) noexcept {
    return std::round(value / step) * step;
}

struct SunAxes { // they depend on the sun alone: a shadow map must not turn with the camera
    math::Vec3 right;
    math::Vec3 up;
    math::Vec3 to_sun;
};

SunAxes axes_of(math::Vec3 to_sun) noexcept {
    const math::Vec3 hint = math::abs(to_sun.y) > 0.99f ? math::axis::z : math::axis::y;
    const math::Vec3 right = math::normalize(math::cross(hint, to_sun));
    return {.right = right, .up = math::cross(to_sun, right), .to_sun = to_sun};
}

Cascade fit(const SunAxes& axes, const Sphere& slice, std::uint32_t resolution) noexcept {
    const auto texels = static_cast<float>(resolution);
    const float half_size = slice.radius * texels / (texels - 2.0f * k_border_texels);
    const float texel = 2.0f * half_size / texels;
    const math::Vec3 center{snap(math::dot(axes.right, slice.center), texel),
                            snap(math::dot(axes.up, slice.center), texel), math::dot(axes.to_sun, slice.center)};

    // Orthographic: x and y in [-1, 1] over the map, depth 0 to 1 through the sphere towards the sun. Casters even
    // nearer to the sun are kept by the pipeline's depth clamp.
    const math::Vec3 x = axes.right / half_size;
    const math::Vec3 y = axes.up / half_size;
    const math::Vec3 z = axes.to_sun * (0.5f / half_size);
    Cascade cascade{.texel_size = texel};
    cascade.world_to_shadow.columns = {
        math::Vec4{x.x, y.x, z.x, 0.0f}, math::Vec4{x.y, y.y, z.y, 0.0f}, math::Vec4{x.z, y.z, z.z, 0.0f},
        math::Vec4{-center.x / half_size, -center.y / half_size, 0.5f - center.z * 0.5f / half_size, 1.0f}};

    // Everything between the far side of the sphere and the sun, however far away.
    cascade.casters = {.origin = axes.right * center.x + axes.up * center.y + axes.to_sun * center.z,
                       .right = axes.right,
                       .up = axes.up,
                       .forward = axes.to_sun,
                       .sides = {.offset = half_size},
                       .top_and_bottom = {.offset = half_size},
                       .near_depth = -half_size,
                       .min_radius = 0.5f * texel,
                       .shows_transparent = false};
    return cascade;
}

} // namespace

std::array<Cascade, k_cascade_count> fit_cascades(const Camera& camera, float aspect, math::Vec3 to_sun,
                                                  const CascadeSettings& settings) noexcept {
    const SunAxes axes = axes_of(to_sun);
    std::array<Cascade, k_cascade_count> cascades;
    float begin = camera.z_near;
    for (std::uint32_t i = 0; i < k_cascade_count; ++i) {
        const float end = slice_end(camera.z_near, settings.distance, i);
        cascades[i] = fit(axes, slice_bounds(camera, aspect, begin, end), settings.resolution);
        cascades[i].blend_start = end - (end - begin) * k_blend_fraction;
        cascades[i].end = end;
        begin = cascades[i].blend_start; // the next cascade also covers the fade
    }
    return cascades;
}

} // namespace bytee::render::detail
