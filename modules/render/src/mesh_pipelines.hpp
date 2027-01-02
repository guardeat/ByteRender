#pragma once

#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>
#include <bytee/render/surface.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace bytee::render::detail {

// How meshes are drawn: for the library's own surface, then for each of `surfaces`.
struct MeshPipelines {
    std::vector<gpu::GraphicsPipeline> scene;  // by MeshVariant::index()
    std::vector<gpu::GraphicsPipeline> shadow; // the same; none for AlphaMode::Transparent
};

[[nodiscard]] core::Result<MeshPipelines> create_mesh_pipelines(gpu::Device& device, std::span<const Surface> surfaces,
                                                                std::uint32_t sample_count);

} // namespace bytee::render::detail
