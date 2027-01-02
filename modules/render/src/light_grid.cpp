#include "light_grid.hpp"

#include <bytee/math/scalar.hpp>

#include <algorithm>
#include <cmath>

namespace bytee::render::detail {

namespace {

constexpr float k_sharpest_edge = 1.0e-4f; // of a cone, in cosines: not 0, which would divide by it

struct TileRange {
    std::uint32_t first = 0;
    std::uint32_t last = 0;
};

GpuLight to_gpu(const PointLight& light) noexcept {
    return {.position = light.position, .range = light.range, .color = light.color * light.intensity};
}

GpuLight to_gpu(const SpotLight& light) noexcept {
    const float outer = std::cos(light.outer_angle);
    const float inner = std::cos(math::min(light.inner_angle, light.outer_angle));
    const float scale = 1.0f / math::max(inner - outer, k_sharpest_edge);
    return {.position = light.position,
            .range = light.range,
            .color = light.color * light.intensity,
            .cone_scale = scale,
            .direction = math::normalize(light.direction),
            .cone_offset = -outer * scale};
}

// The tiles a sphere covers along one axis of the picture. `across`, `depth`: its center. The two lines of sight that
// touch the sphere lie at its angle from the view axis, give or take what its radius covers.
TileRange covered_tiles(float across, float depth, float radius, float tangent, std::uint32_t count) noexcept {
    const float distance = std::sqrt(across * across + depth * depth);
    if (distance <= radius) {
        return {.first = 0, .last = count - 1};
    }
    const float angle = std::atan2(across, depth);
    const float spread = std::asin(radius / distance);
    const auto tile_at = [&](float sight) {
        if (sight <= -math::k_half_pi) {
            return 0u;
        }
        if (sight >= math::k_half_pi) {
            return count - 1;
        }
        const float place = (std::tan(sight) / tangent * 0.5f + 0.5f) * static_cast<float>(count);
        return static_cast<std::uint32_t>(math::clamp(place, 0.0f, static_cast<float>(count - 1)));
    };
    return {.first = tile_at(angle - spread), .last = tile_at(angle + spread)};
}

} // namespace

std::uint32_t light_slice(float depth, float near_depth) noexcept {
    const float slice = std::log2(math::max(depth / near_depth, 1.0f)) * static_cast<float>(k_slices_per_doubling);
    return static_cast<std::uint32_t>(math::min(slice, static_cast<float>(k_light_slices - 1)));
}

void LightGrid::build(const Frame& frame, const CullVolume& view, const LightShadows& shadows) {
    lights_.clear();
    grid_ = {};
    find_candidates(frame, view);
    const std::size_t point_count = frame.point_lights().size();
    for (const Candidate& candidate : candidates_) {
        GpuLight& light = lights_.emplace_back(candidate.light < point_count
                                                   ? to_gpu(frame.point_lights()[candidate.light])
                                                   : to_gpu(frame.spot_lights()[candidate.light - point_count]));
        const MapRange maps = shadows.maps_of(candidate.light);
        light.first_shadow_map = maps.first;
        light.shadow_map_count = maps.count;
        mark(static_cast<std::uint32_t>(lights_.size() - 1), view);
    }
}

void LightGrid::find_candidates(const Frame& frame, const CullVolume& view) {
    candidates_.clear();
    std::uint32_t index = 0;
    const auto collect = [&](const auto& lights) {
        for (const auto& light : lights) {
            const SphereTest test = test_sphere(view, {.center = light.position, .radius = light.range});
            if (light.range > 0.0f && light.intensity > 0.0f && test.in_front && test.in_view) {
                candidates_.push_back({.light = index, .depth = math::dot(light.position - view.origin, view.forward)});
            }
            ++index;
        }
    };
    collect(frame.point_lights());
    collect(frame.spot_lights());
    std::ranges::sort(candidates_, {}, &Candidate::depth);
    dropped_ = 0;
    if (candidates_.size() > k_max_view_lights) {
        dropped_ = static_cast<std::uint32_t>(candidates_.size()) - k_max_view_lights;
        candidates_.resize(k_max_view_lights);
    }
}

void LightGrid::mark(std::uint32_t index, const CullVolume& view) {
    const GpuLight& light = lights_[index];
    const math::Vec3 to_center = light.position - view.origin;
    const float depth = math::dot(to_center, view.forward);
    const auto place = static_cast<std::uint16_t>(index);
    const std::uint32_t last_slice = light_slice(depth + light.range, view.near_depth);
    for (std::uint32_t i = light_slice(depth - light.range, view.near_depth); i <= last_slice; ++i) {
        grid_.slices[i].first = std::min(grid_.slices[i].first, place);
        grid_.slices[i].last = std::max(grid_.slices[i].last, place);
    }

    const TileRange columns = covered_tiles(math::dot(to_center, view.right), depth, light.range,
                                            view.sides.slope / view.sides.scale, k_light_tiles_x);
    const TileRange rows = covered_tiles(-math::dot(to_center, view.up), depth, light.range, // the first is at the top
                                         view.top_and_bottom.slope / view.top_and_bottom.scale, k_light_tiles_y);
    for (std::uint32_t y = rows.first; y <= rows.last; ++y) {
        for (std::uint32_t x = columns.first; x <= columns.last; ++x) {
            grid_.tiles[std::size_t{y} * k_light_tiles_x + x][index / k_tile_word_bits] |=
                1u << (index % k_tile_word_bits);
        }
    }
}

} // namespace bytee::render::detail
