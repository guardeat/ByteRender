#pragma once

#include "mesh_draw.hpp"

#include <bytee/gpu/command_list.hpp>
#include <bytee/gpu/handles.hpp>

#include <cstdint>
#include <span>

namespace bytee::render::detail {

// The meshes one pass draws.
struct MeshCommands {
    std::span<const MeshDraw> draws;
    std::span<const gpu::GraphicsPipeline> pipelines; // by MeshVariant::index()
    std::uint64_t view = 0;                           // device address of the GpuView
    VertexSource skinned_vertices;                    // of this frame
};

// For pipelines that read them: bindless indices.
struct ShadowMaps {
    std::uint32_t sun = 0;
    std::uint32_t lights = 0;
};

void record_meshes(gpu::CommandList& commands, const MeshCommands& meshes, const ShadowMaps& shadow_maps = {});

} // namespace bytee::render::detail
