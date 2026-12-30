#pragma once

#include <bytee/gpu/graph/render_graph.hpp>
#include <bytee/gpu/handles.hpp>
#include <bytee/math/vec.hpp>

#include <cstdint>
#include <vector>

namespace bytee::render::detail {

// One draw command: a part of a page's buffers.
struct MeshDraw {
    gpu::BufferHandle indices;
    std::uint64_t positions = 0; // device addresses of the page
    std::uint64_t attributes = 0;
    std::uint32_t first_index = 0;
    std::uint32_t index_count = 0;
    std::uint32_t first_vertex = 0;
    std::uint32_t first_instance = 0;
    std::uint32_t instance_count = 0;
};

// Draws the scene's meshes into a view's target.
class ScenePass {
private:
    gpu::graph::TextureRef depth_;

public:
    // Set for every draw.
    gpu::graph::TextureRef target;
    math::Vec3 background;
    gpu::GraphicsPipelineHandle pipeline;
    std::uint64_t view = 0; // device address
    std::vector<MeshDraw> draws;

    void setup(gpu::graph::PassBuilder& builder);
    void execute(gpu::graph::PassContext& context);
};

} // namespace bytee::render::detail
