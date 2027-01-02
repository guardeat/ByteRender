#include "fixed_resources.hpp"

#include "scene_items.hpp"
#include "sky_light_pass.hpp"

#include <bytee/render/detail/keep.hpp>

#include <algorithm>
#include <cstddef>
#include <span>
#include <string_view>

namespace bytee::render::detail {

namespace {

constexpr std::uint32_t k_min_shadow_resolution = 64;
constexpr std::uint32_t k_max_shadow_resolution = 8192;
constexpr std::uint32_t k_max_meshes = 1u << k_mesh_slot_bits;

core::Result<void> validate(std::span<const Surface> surfaces) {
    if (surfaces.size() > k_max_surfaces) {
        return core::make_error(core::ErrorCode::InvalidArgument, "create_renderer: {} surfaces, more than {}",
                                surfaces.size(), k_max_surfaces);
    }
    for (std::size_t i = 0; i < surfaces.size(); ++i) {
        if (std::ranges::contains(surfaces.first(i), SurfaceId{surfaces[i]}, &Surface::operator SurfaceId)) {
            return core::make_error(core::ErrorCode::InvalidArgument, "create_renderer: two surfaces named '{}'",
                                    surfaces[i].name);
        }
    }
    return {};
}

core::Result<void> validate_resolution(std::string_view name, std::uint32_t resolution) {
    if (resolution < k_min_shadow_resolution || resolution > k_max_shadow_resolution) {
        return core::make_error(core::ErrorCode::InvalidArgument, "create_renderer: {} is {}, not {} to {}", name,
                                resolution, k_min_shadow_resolution, k_max_shadow_resolution);
    }
    return {};
}

core::Result<void> validate(const RendererDesc& desc) {
    BYTEE_TRY(validate_resolution("shadow_resolution", desc.shadow_resolution));
    BYTEE_TRY(validate_resolution("light_shadow_resolution", desc.light_shadow_resolution));
    if (desc.max_light_shadow_maps > k_max_light_shadow_maps) {
        return core::make_error(core::ErrorCode::InvalidArgument,
                                "create_renderer: max_light_shadow_maps is {}, more than {}",
                                desc.max_light_shadow_maps, k_max_light_shadow_maps);
    }
    if (desc.limits.meshes > k_max_meshes) {
        return core::make_error(core::ErrorCode::InvalidArgument, "create_renderer: room for {} meshes, more than {}",
                                desc.limits.meshes, k_max_meshes);
    }
    if (desc.frames_in_flight == 0) {
        return core::make_error(core::ErrorCode::InvalidArgument, "create_renderer: frames_in_flight is 0");
    }
    return validate(desc.surfaces);
}

} // namespace

core::Result<FixedResources> create_fixed_resources(gpu::Device& device, const RendererDesc& desc) {
    BYTEE_TRY(validate(desc));
    FixedResources fixed{
        .sample_count = desc.sample_count,
        .shadow_resolution = desc.shadow_resolution,
        .light_shadows = {.max_maps = desc.max_light_shadow_maps, .resolution = desc.light_shadow_resolution}};
    BYTEE_TRY(keep(fixed.pipelines, create_pipelines(device, desc)));
    BYTEE_TRY(keep(fixed.samplers, create_samplers(device)));
    BYTEE_TRY(keep(fixed.sky_light, create_sky_light_buffer(device)));
    return fixed;
}

} // namespace bytee::render::detail
