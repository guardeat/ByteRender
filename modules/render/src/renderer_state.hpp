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
        UploadBuffer instance_lists;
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
    std::vector<std::uint64_t> instance_lists_;     // where they and those of the static groups are
    std::array<CullVolume, k_max_views> volumes_{}; // what the views see
    Report report_;
    std::array<Picture, k_max_views> pictures_; // the graph refers to them until it has executed

public:
    RendererState(gpu::Device& device, AssetStore& assets, Pipelines pipelines, gpu::Sampler material_sampler,
                  std::uint32_t frames_in_flight);

    [[nodiscard]] core::Result<void> draw(gpu::graph::RenderGraph& graph, const Frame& frame,
                                          std::span<const View> views);
    [[nodiscard]] const Report& report() const noexcept { return report_; }

private:
    // Fills the pictures with what the views show.
    void find_visible(gpu::graph::RenderGraph& graph, const Frame& frame, std::span<const View> views,
                      const AssetStore::Reader& assets);
    void collect_objects(std::span<const Object> objects, const AssetStore::Reader& assets);
    void collect_static_group(const StaticGroup& group, std::span<const CullVolume> volumes,
                              const AssetStore::Reader& assets);
    // Where the GPU finds the list of instance lists.
    [[nodiscard]] core::Result<std::uint64_t> write_instances();
    [[nodiscard]] core::Result<void> write_materials(const MaterialTable& materials);
    [[nodiscard]] core::Result<void> write_view(const Frame& frame, const Camera& camera, core::Extent3D extent,
                                                std::uint32_t index, std::uint64_t instance_lists);
    void add_passes(gpu::graph::RenderGraph& graph, const View& view, std::uint32_t index);
};

} // namespace bytee::render::detail
