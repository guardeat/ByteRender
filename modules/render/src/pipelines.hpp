#pragma once

#include "mesh_pipelines.hpp"

#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>
#include <bytee/render/renderer.hpp>

#include <cstdint>

namespace bytee::render::detail {

// Every pipeline there will ever be.
struct Pipelines {
    MeshPipelines mesh;
    gpu::GraphicsPipeline sky;
    gpu::GraphicsPipeline resolve;
    gpu::GraphicsPipeline visibility; // of ambient occlusion
    gpu::GraphicsPipeline occlusion;
    gpu::GraphicsPipeline bloom_down;
    gpu::GraphicsPipeline bloom_up;
    gpu::GraphicsPipeline tone_map;
    gpu::GraphicsPipeline lines;
    gpu::ComputePipeline skin;
    gpu::ComputePipeline sky_light;
};

[[nodiscard]] core::Result<Pipelines> create_pipelines(gpu::Device& device, const RendererDesc& desc);

struct Samplers {
    gpu::Sampler material;
    gpu::Sampler shadow;  // compares depths
    gpu::Sampler picture; // bilinear, up to the edge
};

[[nodiscard]] core::Result<Samplers> create_samplers(gpu::Device& device);

} // namespace bytee::render::detail
