#include "fixed_resources.hpp"

#include "scene_items.hpp"
#include "sky_light_pass.hpp"

#include <algorithm>
#include <cstddef>
#include <span>
#include <utility>

namespace bytee::render::detail {

namespace {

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

core::Result<void> validate(const RendererDesc& desc) {
    if (desc.shadow_resolution < 64 || desc.shadow_resolution > 8192) {
        return core::make_error(core::ErrorCode::InvalidArgument,
                                "create_renderer: shadow_resolution is {}, not 64 to 8192", desc.shadow_resolution);
    }
    if (desc.limits.meshes > 1u << k_mesh_slot_bits) {
        return core::make_error(core::ErrorCode::InvalidArgument, "create_renderer: room for {} meshes, more than {}",
                                desc.limits.meshes, 1u << k_mesh_slot_bits);
    }
    if (desc.frames_in_flight == 0) {
        return core::make_error(core::ErrorCode::InvalidArgument, "create_renderer: frames_in_flight is 0");
    }
    return validate(desc.surfaces);
}

} // namespace

core::Result<FixedResources> create_fixed_resources(gpu::Device& device, const RendererDesc& desc) {
    BYTEE_TRY(validate(desc));
    core::Result<Pipelines> pipelines = create_pipelines(device, desc);
    if (!pipelines) {
        return std::move(pipelines).error();
    }
    core::Result<Samplers> samplers = create_samplers(device);
    if (!samplers) {
        return std::move(samplers).error();
    }
    core::Result<gpu::Buffer> sky_light = create_sky_light_buffer(device);
    if (!sky_light) {
        return std::move(sky_light).error();
    }
    return FixedResources{.pipelines = std::move(*pipelines),
                          .samplers = std::move(*samplers),
                          .sky_light = std::move(*sky_light),
                          .sample_count = desc.sample_count,
                          .shadow_resolution = desc.shadow_resolution};
}

} // namespace bytee::render::detail
