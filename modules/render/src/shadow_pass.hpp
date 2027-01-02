#pragma once

#include "mesh_recorder.hpp"
#include "picture_context.hpp"

#include <bytee/core/result.hpp>
#include <bytee/gpu/graph/render_graph.hpp>
#include <bytee/math/mat.hpp>
#include <bytee/math/vec.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace bytee::render::detail {

inline constexpr gpu::Format k_shadow_format = gpu::Format::D32Float;

// One layer of a texture with shadow maps, and who looks into it.
struct ShadowMapDesc {
    std::string_view name;                            // of the texture and the pass
    std::optional<gpu::graph::TextureRef> shared_map; // of an earlier pass; none: this one creates it
    std::uint32_t layer = 0;
    std::uint32_t layer_count = 0;
    std::uint32_t resolution = 0;
    // What throws shadows into it, among everything that is looked at; none: nothing does.
    std::optional<std::uint32_t> volume;
    math::Mat4 world_to_shadow;
    math::Vec3 camera_position; // for vertices that move depending on it
    std::span<const gpu::GraphicsPipeline> pipelines;
};

// Draws what throws shadows, as the sun or a light sees it.
class ShadowPass {
private:
    ShadowMapDesc desc_;
    MeshCommands casters_;
    std::optional<gpu::graph::BufferRef> skinned_buffer_; // none: nothing is skinned
    gpu::graph::TextureRef map_;

public:
    // The graph refers to this pass until it has executed. Returns the texture.
    [[nodiscard]] core::Result<gpu::graph::TextureRef> add_to_graph(const PictureContext& context,
                                                                    const ShadowMapDesc& desc);

    void setup(gpu::graph::PassBuilder& builder);
    void execute(gpu::graph::PassContext& context);

private:
    [[nodiscard]] core::Result<MeshCommands> find_casters(const PictureContext& context) const;
};

} // namespace bytee::render::detail
