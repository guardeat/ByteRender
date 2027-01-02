#pragma once

#include "mesh_draw.hpp"

#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>

#include <array>
#include <cstdint>

namespace bytee::render::detail {

using MeshPipelines = std::array<gpu::GraphicsPipeline, k_mesh_variant_count>; // by MeshVariant::index()

// Every pipeline there will ever be.
struct Pipelines {
    MeshPipelines mesh;
    MeshPipelines shadow; // none for AlphaMode::Transparent
    gpu::GraphicsPipeline sky;
    gpu::GraphicsPipeline resolve;
    gpu::GraphicsPipeline bloom_down;
    gpu::GraphicsPipeline bloom_up;
    gpu::GraphicsPipeline tone_map;
    gpu::GraphicsPipeline lines;
    gpu::ComputePipeline skin;
    gpu::ComputePipeline sky_light;
};

[[nodiscard]] core::Result<Pipelines> create_pipelines(gpu::Device& device, gpu::Format target_format,
                                                       std::uint32_t sample_count);

struct Samplers {
    gpu::Sampler material;
    gpu::Sampler shadow;  // compares depths
    gpu::Sampler picture; // bilinear, up to the edge
};

[[nodiscard]] core::Result<Samplers> create_samplers(gpu::Device& device);

} // namespace bytee::render::detail
