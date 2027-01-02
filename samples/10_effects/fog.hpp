#pragma once

#include <bytee/gpu/device.hpp>
#include <bytee/math/vec.hpp>
#include <bytee/render/effect.hpp>

// Fog that lies on the ground. An effect of the program's own: the renderer only hands it the light and how far
// everything is.
class Fog {
private:
    bytee::gpu::GraphicsPipeline pipeline_;
    bytee::render::SceneImage scene_;
    bytee::gpu::graph::TextureRef output_;

public:
    bytee::math::Vec3 color{0.55f, 0.6f, 0.68f};
    float density = 0.12f; // per world unit, at height 0
    float falloff = 0.55f; // how fast it gets thinner with height

    [[nodiscard]] bytee::core::Result<void> create(bytee::gpu::Device& device);
    void release() noexcept { pipeline_.reset(); } // before the device goes

    // What makes it a render::SceneEffect.
    [[nodiscard]] bytee::gpu::graph::TextureRef add_passes(bytee::gpu::graph::RenderGraph& graph,
                                                           const bytee::render::SceneImage& scene);

    // What makes it a pass of the graph.
    void setup(bytee::gpu::graph::PassBuilder& builder);
    void execute(bytee::gpu::graph::PassContext& context);
};
