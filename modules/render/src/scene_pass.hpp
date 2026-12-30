#pragma once

#include <bytee/gpu/format.hpp>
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

inline constexpr gpu::Format k_light_format = gpu::Format::RGBA16Float;
inline constexpr gpu::Format k_depth_format = gpu::Format::D32Float;

// Draws the scene's meshes as a camera sees them: how much light arrives from where.
class ScenePass {
private:
    gpu::graph::TextureRef light_;

public:
    // Set for every draw.
    core::Extent3D extent;
    math::Vec3 background;
    gpu::GraphicsPipelineHandle pipeline;
    std::uint64_t view = 0; // device address
    std::vector<MeshDraw> draws;

    void setup(gpu::graph::PassBuilder& builder);
    void execute(gpu::graph::PassContext& context);

    // What was drawn, before tone mapping. Valid once the pass is in the graph.
    [[nodiscard]] gpu::graph::TextureRef light() const noexcept { return light_; }
};

} // namespace bytee::render::detail
