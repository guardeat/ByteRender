#include "mesh.frag.hpp"
#include "mesh.vert.hpp"
#include "renderer_state.hpp"

#include <utility>

namespace bytee::render::detail {

core::Result<Pipelines> create_pipelines(gpu::Device& device, gpu::Format target_format) {
    core::Result<gpu::GraphicsPipeline> mesh =
        device.create_graphics_pipeline({.vertex = {.spirv = shaders::mesh_vert},
                                         .fragment = {.spirv = shaders::mesh_frag},
                                         .color_formats = std::span{&target_format, 1},
                                         .depth_format = gpu::Format::D32Float,
                                         .cull = gpu::CullMode::Back,
                                         .depth = {.test = true, .write = true},
                                         .debug_name = "mesh"});
    if (!mesh) {
        return std::move(mesh).error();
    }
    return Pipelines{.mesh = std::move(*mesh)};
}

} // namespace bytee::render::detail
