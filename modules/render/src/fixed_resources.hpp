#pragma once

#include "light_shadows.hpp"
#include "pipelines.hpp"

#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>
#include <bytee/render/renderer.hpp>

#include <cstdint>

namespace bytee::render::detail {

// What create_renderer() makes once and for all.
struct FixedResources {
    Pipelines pipelines;
    Samplers samplers;
    gpu::Buffer sky_light;
    std::uint32_t sample_count = 0;
    std::uint32_t shadow_resolution = 0;
    LightShadowSettings light_shadows;
};

// Checks the description, too.
[[nodiscard]] core::Result<FixedResources> create_fixed_resources(gpu::Device& device, const RendererDesc& desc);

} // namespace bytee::render::detail
