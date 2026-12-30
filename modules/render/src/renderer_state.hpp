#pragma once

#include "asset_store.hpp"
#include "gpu_types.hpp"
#include "pipelines.hpp"
#include "scene_pass.hpp"
#include "tone_map_pass.hpp"
#include "upload_buffer.hpp"

#include <bytee/render/renderer.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace bytee::render::detail {

// What is behind Renderer.
class RendererState {
private:
    // Buffers of one frame in flight.
    struct FrameBuffers {
        UploadBuffer instances;
        UploadBuffer materials;
        std::uint64_t materials_version = 0; // of what `materials` holds
        std::uint64_t materials_address = 0;
        std::array<UploadBuffer, k_max_views> views;
    };

    struct ViewPasses {
        ScenePass scene;
        ToneMapPass tone_map;
    };

    gpu::Device& device_;
    AssetStore& assets_;
    Pipelines pipelines_;
    gpu::Sampler material_sampler_;
    std::vector<FrameBuffers> buffers_;
    std::uint32_t buffer_index_ = 0;

    std::vector<GpuInstance> instances_; // of the frame being drawn
    std::vector<MeshDraw> draws_;
    std::array<ViewPasses, k_max_views> view_passes_; // the graph refers to them until it has executed

public:
    RendererState(gpu::Device& device, AssetStore& assets, Pipelines pipelines, gpu::Sampler material_sampler,
                  std::uint32_t frames_in_flight);

    [[nodiscard]] core::Result<void> draw(gpu::graph::RenderGraph& graph, const Frame& frame,
                                          std::span<const View> views);

private:
    void collect_objects(const Frame& frame, const AssetStore::Reader& assets);
    [[nodiscard]] core::Result<void> write_materials(const MaterialTable& materials);
    [[nodiscard]] core::Result<void> add_view(gpu::graph::RenderGraph& graph, const Frame& frame, const View& view,
                                              std::uint32_t index, std::uint64_t instances);
};

} // namespace bytee::render::detail
