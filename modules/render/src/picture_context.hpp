#pragma once

#include "fixed_resources.hpp"
#include "frame_buffers.hpp"
#include "light_shadows.hpp"
#include "mesh_recorder.hpp"
#include "visible_scene.hpp"

#include <bytee/gpu/graph/render_graph.hpp>
#include <bytee/render/frame.hpp>
#include <bytee/render/report.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace bytee::render::detail {

// What the pictures of a frame have in common, and the shadow maps.
struct PictureContext {
    gpu::Device& device;
    gpu::graph::RenderGraph& graph;
    const Frame& frame;
    const VisibleScene& scene;
    const FixedResources& fixed;
    const LightShadows& light_shadows;
    FrameBuffers& buffers;
    FrameAddresses addresses;
    gpu::graph::BufferRef sky_light;
    std::optional<gpu::graph::BufferRef> skinned_buffer; // none: nothing is skinned
    VertexSource skinned_vertices;
    std::optional<gpu::graph::TextureRef> light_shadow_map; // none: no light casts shadows
    std::vector<Problem>& problems;

    [[nodiscard]] MeshCommands mesh_commands(std::span<const MeshDraw> draws,
                                             std::span<const gpu::GraphicsPipeline> pipelines,
                                             std::uint64_t view) const noexcept {
        return {.draws = draws, .pipelines = pipelines, .view = view, .skinned_vertices = skinned_vertices};
    }
};

} // namespace bytee::render::detail
