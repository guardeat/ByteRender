#pragma once

#include "asset_store.hpp"
#include "fixed_resources.hpp"
#include "frame_buffers.hpp"
#include "light_shadows.hpp"
#include "picture.hpp"
#include "shadow_pass.hpp"
#include "skin_pass.hpp"
#include "skinned_vertices.hpp"
#include "sky_light_pass.hpp"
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
    gpu::Device& device_;
    AssetStore& assets_;
    FixedResources fixed_;
    std::vector<FrameBuffers> buffers_; // one per frame in flight
    std::uint32_t buffer_index_ = 0;
    SkinnedVertices skinned_vertices_;

    // Of the frame being drawn. The graph refers to the passes until it has executed.
    Volumes volumes_;
    std::vector<GpuCascade> cascades_; // of all views
    VisibleScene scene_;
    std::array<Picture, k_max_views> pictures_;
    SkinPass skin_pass_;
    SkyLightPass sky_light_pass_;
    LightShadows light_shadows_;
    std::uint32_t first_light_volume_ = 0; // of the lights' maps
    std::vector<ShadowPass> light_shadow_passes_;
    Report report_;

public:
    RendererState(gpu::Device& device, AssetStore& assets, FixedResources fixed, std::uint32_t frames_in_flight);

    [[nodiscard]] core::Result<void> draw(gpu::graph::RenderGraph& graph, const Frame& frame,
                                          std::span<const View> views, const ParallelFor& parallel_for);
    [[nodiscard]] const Report& report() const noexcept { return report_; }

private:
    [[nodiscard]] FrameBuffers& buffers() noexcept { return buffers_[buffer_index_]; }

    [[nodiscard]] core::Result<void> add_passes(gpu::graph::RenderGraph& graph, const Frame& frame,
                                                std::span<const View> views, const ParallelFor& parallel_for);
    void begin_pictures(const gpu::graph::RenderGraph& graph, const Frame& frame, std::span<const View> views);
    // After every picture has begun.
    void find_light_shadows(const Frame& frame, std::span<const CullVolume> cameras);
    // Finds out what is visible and writes what every picture needs for the GPU.
    [[nodiscard]] core::Result<FrameAddresses> prepare(const Frame& frame, const ParallelFor& parallel_for);
    [[nodiscard]] gpu::graph::BufferRef add_sky_light_pass(gpu::graph::RenderGraph& graph,
                                                           const FrameAddresses& addresses);
    [[nodiscard]] core::Result<std::optional<gpu::graph::BufferRef>> add_skin_pass(gpu::graph::RenderGraph& graph);
    // The texture with the maps of all lights, if any casts shadows. `camera_position`: for vertices that move
    // depending on it.
    [[nodiscard]] core::Result<std::optional<gpu::graph::TextureRef>>
    add_light_shadow_passes(const PictureContext& context, math::Vec3 camera_position);
};

} // namespace bytee::render::detail
