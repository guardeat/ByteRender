#pragma once

#include <bytee/gpu/graph/render_graph.hpp>
#include <bytee/gpu/handles.hpp>
#include <bytee/render/effect.hpp>

#include <array>
#include <cstdint>
#include <optional>

namespace bytee::render::detail {

// One step of Bloom: draws `source` into a picture of another size: halves it, or blurs it and mixes it with a sharp
// one.
class BloomPass {
private:
    gpu::graph::TextureRef output_;

public:
    // Set for every draw.
    gpu::graph::TextureRef source;
    std::optional<gpu::graph::TextureRef> sharp; // as large as the output; none: nothing is mixed
    core::Extent3D extent;
    gpu::GraphicsPipelineHandle pipeline;
    gpu::SamplerHandle sampler;
    float amount = 0.0f; // of `source` in the mixture
    bool calms = false;  // single bright pixels

    void setup(gpu::graph::PassBuilder& builder);
    void execute(gpu::graph::PassContext& context);

    [[nodiscard]] gpu::graph::TextureRef output() const noexcept { return output_; }
};

// Scatters a part of the light around where it comes from, as lenses and eyes do. The light is halved in size again and
// again; then each size is mixed with the next smaller one, so the blur is wide and smooth but cheap. No light is
// added: even surfaces stay as they are. A SceneEffect.
class Bloom {
private:
    static constexpr std::uint32_t k_max_levels = 6;

    std::array<BloomPass, k_max_levels> down_;
    std::array<BloomPass, k_max_levels> up_;

public:
    // Set for every draw.
    gpu::GraphicsPipelineHandle down_pipeline;
    gpu::GraphicsPipelineHandle up_pipeline;
    gpu::SamplerHandle sampler; // bilinear, up to the edge
    float strength = 0.0f;      // the part that is scattered

    [[nodiscard]] gpu::graph::TextureRef add_passes(gpu::graph::RenderGraph& graph, const SceneImage& scene);
};

} // namespace bytee::render::detail
