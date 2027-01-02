#pragma once

#include "mesh_recorder.hpp"

#include <bytee/gpu/format.hpp>
#include <bytee/gpu/graph/render_graph.hpp>
#include <bytee/math/vec.hpp>
#include <bytee/render/effect.hpp>

#include <cstdint>
#include <optional>

namespace bytee::render::detail {

inline constexpr gpu::Format k_depth_format = gpu::Format::D32Float;

struct SkyDraw {           // push constants: shaders/sky_draw.glsl
    std::uint64_t sky = 0; // device address
    math::Vec3 forward;
    math::Vec3 right;
    math::Vec3 up;
    std::uint32_t padding = 0;
};

struct SkyCommands {
    gpu::GraphicsPipelineHandle pipeline;
    SkyDraw draw;
};

// Draws the scene as a camera sees it: how much light arrives from where.
class ScenePass {
private:
    gpu::graph::TextureRef light_;
    gpu::graph::TextureRef depth_;

public:
    // Set for every draw.
    core::Extent3D extent;
    std::uint32_t sample_count = 1;
    bool keeps_depth = false; // for passes after this one
    MeshCommands solid;
    MeshCommands transparent;
    std::optional<SkyCommands> sky; // none: the background
    math::Vec3 background;
    gpu::graph::BufferRef sky_light;
    std::optional<gpu::graph::BufferRef> skinned_buffer;    // none: nothing is skinned
    std::optional<gpu::graph::TextureRef> shadow_map;       // none: the sun casts no shadows
    std::optional<gpu::graph::TextureRef> light_shadow_map; // none: no light does

    void setup(gpu::graph::PassBuilder& builder);
    void execute(gpu::graph::PassContext& context);

    // What was drawn, before tone mapping, with all its samples. Valid once the pass is in the graph.
    [[nodiscard]] gpu::graph::TextureRef light() const noexcept { return light_; }
    [[nodiscard]] gpu::graph::TextureRef depth() const noexcept { return depth_; }
};

} // namespace bytee::render::detail
