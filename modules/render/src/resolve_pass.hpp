#pragma once

#include <bytee/gpu/graph/render_graph.hpp>
#include <bytee/gpu/handles.hpp>

namespace bytee::render::detail {

inline constexpr gpu::Format k_distance_format = gpu::Format::R32Float;

// Brings the samples of each pixel together, for effects: light as SceneImage::light, depth as SceneImage::distance.
class ResolvePass {
private:
    gpu::graph::TextureRef light_;
    gpu::graph::TextureRef distance_;

public:
    // Set for every draw.
    gpu::graph::TextureRef source_light;
    gpu::graph::TextureRef source_depth;
    gpu::GraphicsPipelineHandle pipeline;
    float exposure = 1.0f;
    float z_near = 0.0f;

    void setup(gpu::graph::PassBuilder& builder);
    void execute(gpu::graph::PassContext& context);

    // Valid once the pass is in the graph.
    [[nodiscard]] gpu::graph::TextureRef light() const noexcept { return light_; }
    [[nodiscard]] gpu::graph::TextureRef distance() const noexcept { return distance_; }
};

} // namespace bytee::render::detail
