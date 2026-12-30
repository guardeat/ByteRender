#pragma once

#include "skinning.hpp"

#include <bytee/gpu/graph/render_graph.hpp>
#include <bytee/gpu/handles.hpp>

#include <cstdint>
#include <span>

namespace bytee::render::detail {

// Moves the vertices of all visible characters, once per frame: every later pass draws them like any other mesh.
class SkinPass {
public:
    // Set for every draw.
    gpu::graph::BufferRef output;
    gpu::ComputePipelineHandle pipeline;
    std::uint64_t output_positions = 0; // device addresses
    std::uint64_t output_attributes = 0;
    std::uint64_t joints = 0;
    std::span<const SkinJob> jobs;

    void setup(gpu::graph::PassBuilder& builder);
    void execute(gpu::graph::PassContext& context);
};

} // namespace bytee::render::detail
