#pragma once

#include "asset_store.hpp"
#include "cascades.hpp"
#include "culling.hpp"
#include "frame_buffers.hpp"
#include "line_pass.hpp"
#include "pipelines.hpp"
#include "scene_pass.hpp"
#include "shadow_pass.hpp"
#include "skin_pass.hpp"
#include "skinned_vertices.hpp"
#include "tone_map_pass.hpp"
#include "visible_scene.hpp"

#include <bytee/render/renderer.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace bytee::render::detail {

// What is behind Renderer.
class RendererState {
private:
    // One view of the frame being drawn, and the passes that make its picture.
    struct Picture {
        View view;
        core::Extent3D extent;
        float aspect = 1.0f;
        std::optional<std::array<Cascade, k_cascade_count>> cascades; // none: the sun casts no shadows
        std::uint32_t first_cascade = 0;                              // among gpu_cascades_
        std::uint32_t first_cascade_volume = 0;                       // among volumes_, after those of the pictures
        std::array<ShadowPass, k_cascade_count> shadow_passes;
        ScenePass scene_pass;
        ToneMapPass tone_map_pass;
        LinePass line_pass;
    };

    // Where the frame's data is, for the GPU.
    struct FrameAddresses {
        std::uint64_t materials = 0;
        std::uint64_t instance_lists = 0;
        std::uint64_t cascades = 0;
        std::uint64_t lines = 0;
    };

    gpu::Device& device_;
    AssetStore& assets_;
    Pipelines pipelines_;
    Samplers samplers_;
    std::uint32_t sample_count_;
    std::uint32_t shadow_resolution_;
    std::vector<FrameBuffers> buffers_; // one per frame in flight
    std::uint32_t buffer_index_ = 0;
    SkinnedVertices skinned_vertices_;

    // Of the frame being drawn. The graph refers to the passes until it has executed.
    VisibleScene scene_;
    std::array<Picture, k_max_views> pictures_;
    std::vector<CullVolume> volumes_; // what each picture shows, then what each cascade does
    std::vector<GpuCascade> gpu_cascades_;
    std::optional<gpu::graph::BufferRef> skinned_buffer_; // none: nothing is skinned
    SkinPass skin_pass_;
    Report report_;

public:
    RendererState(gpu::Device& device, AssetStore& assets, Pipelines pipelines, Samplers samplers,
                  const RendererDesc& desc);

    [[nodiscard]] core::Result<void> draw(gpu::graph::RenderGraph& graph, const Frame& frame,
                                          std::span<const View> views);
    [[nodiscard]] const Report& report() const noexcept { return report_; }

private:
    [[nodiscard]] FrameBuffers& buffers() noexcept { return buffers_[buffer_index_]; }

    void set_up_pictures(const gpu::graph::RenderGraph& graph, const Frame& frame, std::span<const View> views);
    [[nodiscard]] core::Result<FrameAddresses> find_and_upload(const Frame& frame);
    [[nodiscard]] core::Result<void> add_skin_pass(gpu::graph::RenderGraph& graph);
    [[nodiscard]] core::Result<void> add_shadow_passes(gpu::graph::RenderGraph& graph, Picture& picture,
                                                       const FrameAddresses& addresses);
    [[nodiscard]] core::Result<void> add_scene_pass(gpu::graph::RenderGraph& graph, const Frame& frame,
                                                    Picture& picture, std::uint32_t index,
                                                    const FrameAddresses& addresses);
    void add_finishing_passes(gpu::graph::RenderGraph& graph, const Frame& frame, Picture& picture,
                              const FrameAddresses& addresses);
    void report_views(std::span<const Picture> pictures);

    [[nodiscard]] MeshCommands commands_for(const DrawList& objects, const MeshPipelines& pipelines,
                                            std::uint64_t view) const noexcept;
};

} // namespace bytee::render::detail
