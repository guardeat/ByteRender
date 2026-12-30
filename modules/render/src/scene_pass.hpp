#pragma once

#include "mesh_draw.hpp"

#include <bytee/gpu/format.hpp>
#include <bytee/gpu/graph/render_graph.hpp>
#include <bytee/gpu/handles.hpp>
#include <bytee/math/vec.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace bytee::render::detail {

inline constexpr gpu::Format k_light_format = gpu::Format::RGBA16Float;
inline constexpr gpu::Format k_depth_format = gpu::Format::D32Float;

// Draws the scene's meshes as a camera sees them: how much light arrives from where.
class ScenePass {
private:
    gpu::graph::TextureRef light_;

public:
    // Set for every draw.
    core::Extent3D extent;
    std::uint32_t sample_count = 1;
    math::Vec3 background;
    std::array<gpu::GraphicsPipelineHandle, k_mesh_variant_count> pipelines;
    std::uint64_t view = 0; // device address
    std::span<const MeshDraw> draws;
    std::optional<gpu::graph::BufferRef> skinned_buffer; // none: nothing is skinned
    VertexSource skinned_vertices;

    void setup(gpu::graph::PassBuilder& builder);
    void execute(gpu::graph::PassContext& context);

    // What was drawn, before tone mapping, with all its samples. Valid once the pass is in the graph.
    [[nodiscard]] gpu::graph::TextureRef light() const noexcept { return light_; }
};

} // namespace bytee::render::detail
