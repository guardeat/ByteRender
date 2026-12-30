#pragma once

#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>

namespace bytee::render::detail {

// Every pipeline there will ever be.
struct Pipelines {
    gpu::GraphicsPipeline mesh;
    gpu::GraphicsPipeline tone_map;
};

[[nodiscard]] core::Result<Pipelines> create_pipelines(gpu::Device& device, gpu::Format target_format);
[[nodiscard]] core::Result<gpu::Sampler> create_material_sampler(gpu::Device& device);

} // namespace bytee::render::detail
