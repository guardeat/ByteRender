#pragma once

#include <bytee/gpu/graph/render_graph.hpp>
#include <bytee/gpu/handles.hpp>
#include <bytee/math/mat.hpp>

#include <cstdint>

namespace bytee::render::detail {

// Draws the frame's lines over the finished picture.
class LinePass {
private:
    bool target_encodes_ = false; // the target's format turns linear colors into sRGB

public:
    // Set for every draw.
    gpu::graph::TextureRef target;
    gpu::GraphicsPipelineHandle pipeline;
    math::Mat4 view_projection;
    std::uint64_t vertices = 0; // device address
    std::uint32_t vertex_count = 0;

    void setup(gpu::graph::PassBuilder& builder);
    void execute(gpu::graph::PassContext& context);
};

} // namespace bytee::render::detail
