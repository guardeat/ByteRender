#pragma once

#include <bytee/gpu/graph/render_graph.hpp>
#include <bytee/gpu/handles.hpp>

namespace bytee::render::detail {

// Brings the light the scene pass has collected into the range of the target, and its samples together.
class ToneMapPass {
private:
    bool target_encodes_ = false; // the target's format turns linear colors into sRGB

public:
    // Set for every draw.
    gpu::graph::TextureRef source;
    gpu::graph::TextureRef target;
    gpu::GraphicsPipelineHandle pipeline;
    float exposure = 1.0f;

    void setup(gpu::graph::PassBuilder& builder);
    void execute(gpu::graph::PassContext& context);
};

} // namespace bytee::render::detail
