#pragma once

#include "mesh_draw.hpp"

#include <bytee/gpu/command_list.hpp>
#include <bytee/gpu/handles.hpp>

#include <array>
#include <cstdint>
#include <span>

namespace bytee::render::detail {

using MeshPipelineHandles = std::array<gpu::GraphicsPipelineHandle, k_mesh_variant_count>; // by MeshVariant::index()

// The meshes one pass draws.
struct MeshCommands {
    std::span<const MeshDraw> draws;
    MeshPipelineHandles pipelines;
    std::uint64_t view = 0;        // device address of the GpuView
    VertexSource skinned_vertices; // of this frame
};

// `shadow_map`: bindless index, for pipelines that read it.
void record_meshes(gpu::CommandList& commands, const MeshCommands& meshes, std::uint32_t shadow_map = 0);

} // namespace bytee::render::detail
