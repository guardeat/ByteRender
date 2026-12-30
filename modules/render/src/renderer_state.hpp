#pragma once

#include "asset_store.hpp"
#include "draw_list.hpp"
#include "gpu_types.hpp"
#include "pipelines.hpp"
#include "scene_items.hpp"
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
        std::array<UploadBuffer, k_max_views> visible;
        std::array<UploadBuffer, k_max_views> views;
    };

    // One picture: what it shows and the passes that draw it.
    struct Picture {
        DrawList objects;
        ScenePass scene;
        ToneMapPass tone_map;
    };

    gpu::Device& device_;
    AssetStore& assets_;
    Pipelines pipelines_;
    gpu::Sampler material_sampler_;
    std::vector<FrameBuffers> buffers_;
    std::uint32_t buffer_index_ = 0;

    SceneItems items_; // of the frame being drawn
    InstanceList instances_;
    std::array<Picture, k_max_views> pictures_; // the graph refers to them until it has executed

public:
    RendererState(gpu::Device& device, AssetStore& assets, Pipelines pipelines, gpu::Sampler material_sampler,
                  std::uint32_t frames_in_flight);

    [[nodiscard]] core::Result<void> draw(gpu::graph::RenderGraph& graph, const Frame& frame,
                                          std::span<const View> views);

private:
    void collect_items(std::span<const Object> objects, const AssetStore::Reader& assets);
    [[nodiscard]] core::Result<void> write_materials(const MaterialTable& materials);
    [[nodiscard]] core::Result<void> write_view(const Frame& frame, const Camera& camera, core::Extent3D extent,
                                                std::uint32_t index, std::uint64_t instances);
    void add_passes(gpu::graph::RenderGraph& graph, const View& view, std::uint32_t index);
};

} // namespace bytee::render::detail
