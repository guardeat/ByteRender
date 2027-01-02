#pragma once

#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>
#include <bytee/render/renderer.hpp>

#include <vector>

namespace bytee::render::detail {

// How meshes are drawn: for the library's own surface, then for each of `surfaces`.
struct MeshPipelines {
    std::vector<gpu::GraphicsPipeline> scene;        // by MeshVariant::index()
    std::vector<gpu::GraphicsPipeline> sun_shadow;   // the same; none for AlphaMode::Transparent
    std::vector<gpu::GraphicsPipeline> light_shadow; // the same; empty if lights never cast shadows
};

[[nodiscard]] core::Result<MeshPipelines> create_mesh_pipelines(gpu::Device& device, const RendererDesc& desc);

} // namespace bytee::render::detail
