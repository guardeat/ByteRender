#pragma once

#include <bytee/gpu/graph/render_graph.hpp>
#include <bytee/gpu/handles.hpp>
#include <bytee/math/vec.hpp>
#include <bytee/render/effect.hpp>

#include <cstdint>

namespace bytee::render::detail {

inline constexpr gpu::Format k_visibility_format = gpu::Format::R8Unorm;

struct OcclusionSettings { // of both passes
    math::Vec2 view_size;  // half of what is seen at a distance of 1
    float radius = 0.0f;
    float strength = 0.0f;
};

// How much of the light from around reaches each place, for every second pixel of every second row.
class VisibilityPass {
private:
    gpu::graph::TextureRef output_;

public:
    // Set for every draw.
    gpu::graph::TextureRef distance;
    gpu::GraphicsPipelineHandle pipeline;
    OcclusionSettings settings;

    void setup(gpu::graph::PassBuilder& builder);
    void execute(gpu::graph::PassContext& context);

    [[nodiscard]] gpu::graph::TextureRef output() const noexcept { return output_; }
};

// Takes the light that does not arrive.
class OcclusionPass {
private:
    gpu::graph::TextureRef output_;

public:
    // Set for every draw.
    gpu::graph::TextureRef light; // alpha: the part of it that nothing around can block
    gpu::graph::TextureRef distance;
    gpu::graph::TextureRef visibility;
    gpu::GraphicsPipelineHandle pipeline;
    OcclusionSettings settings;

    void setup(gpu::graph::PassBuilder& builder);
    void execute(gpu::graph::PassContext& context);

    [[nodiscard]] gpu::graph::TextureRef output() const noexcept { return output_; }
};

// Ambient occlusion: corners and creases are darker, because less of the sky reaches them. A SceneEffect, but only for
// the light as the scene pass leaves it: nothing may come before.
class AmbientOcclusion {
private:
    VisibilityPass visibility_pass_;
    OcclusionPass occlusion_pass_;

public:
    // Set for every draw.
    gpu::GraphicsPipelineHandle visibility_pipeline;
    gpu::GraphicsPipelineHandle occlusion_pipeline;

    [[nodiscard]] gpu::graph::TextureRef add_passes(gpu::graph::RenderGraph& graph, const SceneImage& scene);
};

} // namespace bytee::render::detail
