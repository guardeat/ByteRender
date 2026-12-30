#pragma once

#include "mesh_draw.hpp"

#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>

#include <array>
#include <cstdint>

namespace bytee::render::detail {

// Every pipeline there will ever be.
struct Pipelines {
    std::array<gpu::GraphicsPipeline, k_mesh_variant_count> mesh; // by MeshVariant
    gpu::GraphicsPipeline tone_map;
    gpu::GraphicsPipeline lines;
    gpu::ComputePipeline skin;
};

[[nodiscard]] core::Result<Pipelines> create_pipelines(gpu::Device& device, gpu::Format target_format,
                                                       std::uint32_t sample_count);
[[nodiscard]] core::Result<gpu::Sampler> create_material_sampler(gpu::Device& device);

} // namespace bytee::render::detail
