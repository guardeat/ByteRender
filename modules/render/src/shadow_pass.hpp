#pragma once

#include "mesh_recorder.hpp"

#include <bytee/gpu/graph/render_graph.hpp>

#include <cstdint>
#include <optional>

namespace bytee::render::detail {

inline constexpr gpu::Format k_shadow_format = gpu::Format::D32Float;

// Draws one cascade's casters as the sun sees them, into its layer of the shadow map.
class ShadowPass {
public:
    // Set for every draw.
    gpu::graph::TextureRef map; // none: this pass creates it
    std::uint32_t cascade = 0;
    std::uint32_t resolution = 0;
    MeshCommands casters;
    std::optional<gpu::graph::BufferRef> skinned_buffer; // none: nothing is skinned

    void setup(gpu::graph::PassBuilder& builder);
    void execute(gpu::graph::PassContext& context);
};

} // namespace bytee::render::detail
