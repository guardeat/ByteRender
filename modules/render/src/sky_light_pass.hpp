#pragma once

#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>
#include <bytee/gpu/graph/render_graph.hpp>
#include <bytee/gpu/handles.hpp>

#include <cstdint>

namespace bytee::render::detail {

// Where the GPU keeps what SkyLightPass finds out. Every frame overwrites the last one's.
[[nodiscard]] core::Result<gpu::Buffer> create_sky_light_buffer(gpu::Device& device);

// Computes the light that comes from the sky, once per frame: ambient light always fits what is seen of the sky.
class SkyLightPass {
public:
    // Set for every draw.
    gpu::graph::BufferRef output;
    gpu::ComputePipelineHandle pipeline;
    std::uint64_t sky = 0; // device addresses
    std::uint64_t sky_light = 0;

    void setup(gpu::graph::PassBuilder& builder);
    void execute(gpu::graph::PassContext& context);
};

} // namespace bytee::render::detail
