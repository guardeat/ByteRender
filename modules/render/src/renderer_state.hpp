#pragma once

#include "asset_store.hpp"
#include "gpu_types.hpp"
#include "scene_pass.hpp"
#include "upload_buffer.hpp"

#include <bytee/render/renderer.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace bytee::render::detail {

struct Pipelines {
    gpu::GraphicsPipeline mesh;
};

[[nodiscard]] core::Result<Pipelines> create_pipelines(gpu::Device& device, gpu::Format target_format);

// What is behind Renderer.
class RendererState {
private:
    // Buffers of one frame in flight.
    struct FrameBuffers {
        UploadBuffer instances;
        std::array<UploadBuffer, k_max_views> views;
    };

    gpu::Device& device_;
    AssetStore& assets_;
    Pipelines pipelines_;
    std::vector<FrameBuffers> buffers_;
    std::uint32_t buffer_index_ = 0;

    std::vector<GpuInstance> instances_; // of the frame being drawn
    std::vector<MeshDraw> draws_;
    std::array<ScenePass, k_max_views> scene_passes_; // the graph refers to them until it has executed

public:
    RendererState(gpu::Device& device, AssetStore& assets, Pipelines pipelines, std::uint32_t frames_in_flight);

    [[nodiscard]] core::Result<void> draw(gpu::graph::RenderGraph& graph, const Frame& frame,
                                          std::span<const View> views);

private:
    void collect_objects(const Frame& frame);
    [[nodiscard]] core::Result<void> add_view(gpu::graph::RenderGraph& graph, const Frame& frame, const View& view,
                                              std::uint32_t index, std::uint64_t instances);
};

} // namespace bytee::render::detail
