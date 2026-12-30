#pragma once

#include "asset_store.hpp"
#include "culling.hpp"
#include "gpu_types.hpp"
#include "line_pass.hpp"
#include "pipelines.hpp"
#include "scene_pass.hpp"
#include "skin_pass.hpp"
#include "skinned_vertices.hpp"
#include "tone_map_pass.hpp"
#include "upload_buffer.hpp"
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
    // What the CPU writes for one frame in flight.
    struct FrameBuffers {
        UploadBuffer instances;
        UploadBuffer instance_lists;
        UploadBuffer materials;
        std::uint64_t materials_version = 0; // of what `materials` holds
        std::uint64_t materials_address = 0;
        UploadBuffer joints;
        UploadBuffer lines;
        std::array<UploadBuffer, k_max_views> visible;
        std::array<UploadBuffer, k_max_views> views;
    };

    // Where this frame's data is, for the GPU.
    struct FrameAddresses {
        std::uint64_t instance_lists = 0;
        std::uint64_t materials = 0;
        std::uint64_t lines = 0;
    };

    // The passes that make one picture.
    struct PicturePasses {
        ScenePass scene;
        ToneMapPass tone_map;
        LinePass lines;
    };

    gpu::Device& device_;
    AssetStore& assets_;
    Pipelines pipelines_;
    gpu::Sampler material_sampler_;
    std::vector<FrameBuffers> buffers_;
    std::uint32_t buffer_index_ = 0;
    std::uint32_t sample_count_;
    SkinnedVertices skinned_vertices_;

    // Of the frame being drawn.
    VisibleScene scene_;
    std::vector<CullVolume> volumes_;
    std::optional<gpu::graph::BufferRef> skinned_buffer_; // none: nothing is skinned
    Report report_;

    // The graph refers to them until it has executed.
    SkinPass skin_pass_;
    std::array<PicturePasses, k_max_views> pictures_;

public:
    RendererState(gpu::Device& device, AssetStore& assets, Pipelines pipelines, gpu::Sampler material_sampler,
                  std::uint32_t frames_in_flight, std::uint32_t sample_count);

    [[nodiscard]] core::Result<void> draw(gpu::graph::RenderGraph& graph, const Frame& frame,
                                          std::span<const View> views);
    [[nodiscard]] const Report& report() const noexcept { return report_; }

private:
    [[nodiscard]] FrameBuffers& buffers() noexcept { return buffers_[buffer_index_]; }

    [[nodiscard]] core::Result<std::uint64_t> write_materials(const MaterialTable& materials);
    [[nodiscard]] core::Result<std::uint64_t> write_instances();
    [[nodiscard]] core::Result<void> add_skin_pass(gpu::graph::RenderGraph& graph);
    [[nodiscard]] core::Result<void> add_picture(gpu::graph::RenderGraph& graph, const Frame& frame, const View& view,
                                                 std::uint32_t index, const FrameAddresses& addresses);
};

} // namespace bytee::render::detail
