#include "light_shadows.hpp"

#include <bytee/math/scalar.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace bytee::render::detail {

namespace {

constexpr float k_widest_cone = math::radians(60.0f); // of one map; its middle would get few texels beyond
constexpr float k_border_texels = 3.0f;               // around what the light reaches: the filter's width
constexpr float k_nearest_start = 1.0e-3f;            // a perspective cannot begin at 0

// The six maps of a point light: shaders/light_shadow.glsl has the same order.
constexpr std::array k_directions{math::Vec3{1.0f, 0.0f, 0.0f}, math::Vec3{-1.0f, 0.0f, 0.0f},
                                  math::Vec3{0.0f, 1.0f, 0.0f}, math::Vec3{0.0f, -1.0f, 0.0f},
                                  math::Vec3{0.0f, 0.0f, 1.0f}, math::Vec3{0.0f, 0.0f, -1.0f}};

struct Lens {
    math::Vec3 position;
    math::Vec3 forward;
    float tangent = 1.0f; // of half the angle it must see
    float start = 0.0f;
    float range = 0.0f;
};

LightShadowMap fit(const Lens& lens, std::uint32_t resolution) noexcept {
    const auto texels = static_cast<float>(resolution);
    const float tangent = lens.tangent * texels / (texels - 2.0f * k_border_texels);
    const math::Vec3 hint = math::abs(lens.forward.y) > 0.99f ? math::axis::z : math::axis::y;
    const math::Vec3 right = math::normalize(math::cross(lens.forward, hint));
    const math::Vec3 up = math::cross(right, lens.forward);

    const math::Vec3 x = right / tangent;
    const math::Vec3 y = up / tangent;
    const math::Vec3 w = lens.forward;
    const math::Vec3 from = lens.position;
    LightShadowMap map{.texel_size = 2.0f * tangent / texels};
    map.world_to_shadow.columns = {
        math::Vec4{x.x, y.x, 0.0f, w.x}, math::Vec4{x.y, y.y, 0.0f, w.y}, math::Vec4{x.z, y.z, 0.0f, w.z},
        math::Vec4{-math::dot(x, from), -math::dot(y, from), lens.start, -math::dot(w, from)}};

    const float scale = 1.0f / std::sqrt(1.0f + tangent * tangent);
    const CullVolume::Edge edge{.scale = scale, .slope = tangent * scale};
    map.casters = {.origin = from,
                   .right = right,
                   .up = up,
                   .forward = lens.forward,
                   .sides = edge,
                   .top_and_bottom = edge,
                   .near_depth = lens.start,
                   .far_depth = lens.range,
                   .min_radius_per_depth = 0.5f * map.texel_size,
                   .shows_transparent = false};
    return map;
}

// None: the light reaches into no picture.
std::optional<float> distance_to_nearest(std::span<const CullVolume> cameras, const Sphere& lit) noexcept {
    std::optional<float> nearest;
    for (const CullVolume& camera : cameras) {
        const SphereTest test = test_sphere(camera, lit);
        if (test.in_front && test.in_view) {
            const float distance = math::length(lit.center - camera.origin);
            nearest = math::min(distance, nearest.value_or(distance));
        }
    }
    return nearest;
}

} // namespace

LightShadows::Candidate LightShadows::to_candidate(const PointLight& light) noexcept {
    return {.position = light.position, .start = light.shadow_start, .range = light.range};
}

LightShadows::Candidate LightShadows::to_candidate(const SpotLight& light) noexcept {
    Candidate candidate{.position = light.position, .start = light.shadow_start, .range = light.range};
    if (light.outer_angle <= k_widest_cone) {
        candidate.cone = {.direction = math::normalize(light.direction), .angle = light.outer_angle};
    }
    return candidate;
}

void LightShadows::find(const Frame& frame, std::span<const CullVolume> cameras, const LightShadowSettings& settings) {
    lights_.clear();
    maps_.clear();
    left_out_ = 0;
    find_candidates(frame, cameras);
    for (const Candidate& candidate : candidates_) {
        const std::size_t needed = candidate.cone ? 1 : k_directions.size();
        if (maps_.size() + needed > settings.max_maps) {
            ++left_out_; // a later one may need less
            continue;
        }
        lights_.push_back(
            {.light = candidate.light,
             .lit = {.center = candidate.position, .radius = candidate.range},
             .maps = {.first = static_cast<std::uint32_t>(maps_.size()), .count = static_cast<std::uint32_t>(needed)}});
        add_maps(candidate, settings.resolution);
    }
}

void LightShadows::find_candidates(const Frame& frame, std::span<const CullVolume> cameras) {
    candidates_.clear();
    std::uint32_t index = 0;
    const auto collect = [&](const auto& lights) {
        for (const auto& light : lights) {
            const std::uint32_t place = index++;
            if (!light.casts_shadows || !(light.intensity > 0.0f) || !(light.range > light.shadow_start)) {
                continue;
            }
            if (const auto distance = distance_to_nearest(cameras, {.center = light.position, .radius = light.range})) {
                Candidate& candidate = candidates_.emplace_back(to_candidate(light));
                candidate.light = place;
                candidate.start = math::max(candidate.start, k_nearest_start);
                candidate.distance = *distance;
            }
        }
    };
    collect(frame.point_lights());
    collect(frame.spot_lights());
    std::ranges::sort(candidates_, [](const Candidate& a, const Candidate& b) {
        return a.distance != b.distance ? a.distance < b.distance : a.light < b.light;
    });
}

void LightShadows::add_maps(const Candidate& light, std::uint32_t resolution) {
    Lens lens{.position = light.position, .start = light.start, .range = light.range};
    if (light.cone) {
        lens.forward = light.cone->direction;
        lens.tangent = std::tan(light.cone->angle);
        maps_.push_back(fit(lens, resolution));
        return;
    }
    for (const math::Vec3& direction : k_directions) {
        lens.forward = direction;
        maps_.push_back(fit(lens, resolution));
    }
}

void LightShadows::add_casters(Volumes& volumes) const {
    for (const LightMaps& light : lights_) {
        const std::span<const LightShadowMap> maps = std::span{maps_}.subspan(light.maps.first, light.maps.count);
        if (maps.size() == 1) { // two tests would cost more than one
            volumes.add(maps.front().casters);
            continue;
        }
        volumes.begin_group(light.lit);
        for (const LightShadowMap& map : maps) {
            volumes.add_to_group(map.casters);
        }
    }
}

MapRange LightShadows::maps_of(std::uint32_t light) const noexcept {
    const auto found = std::ranges::find(lights_, light, &LightMaps::light);
    return found == lights_.end() ? MapRange{} : found->maps;
}

} // namespace bytee::render::detail
