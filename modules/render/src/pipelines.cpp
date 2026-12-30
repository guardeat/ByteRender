#include "pipelines.hpp"

#include "fullscreen.vert.hpp"
#include "mesh.frag.hpp"
#include "mesh.vert.hpp"
#include "scene_pass.hpp"
#include "tone_map.frag.hpp"

#include <span>
#include <utility>

namespace bytee::render::detail {

core::Result<Pipelines> create_pipelines(gpu::Device& device, gpu::Format target_format) {
    core::Result<gpu::GraphicsPipeline> mesh =
        device.create_graphics_pipeline({.vertex = {.spirv = shaders::mesh_vert},
                                         .fragment = {.spirv = shaders::mesh_frag},
                                         .color_formats = std::span{&k_light_format, 1},
                                         .depth_format = k_depth_format,
                                         .cull = gpu::CullMode::Back,
                                         .depth = {.test = true, .write = true},
                                         .debug_name = "mesh"});
    if (!mesh) {
        return std::move(mesh).error();
    }
    core::Result<gpu::GraphicsPipeline> tone_map =
        device.create_graphics_pipeline({.vertex = {.spirv = shaders::fullscreen_vert},
                                         .fragment = {.spirv = shaders::tone_map_frag},
                                         .color_formats = std::span{&target_format, 1},
                                         .debug_name = "tone map"});
    if (!tone_map) {
        return std::move(tone_map).error();
    }
    return Pipelines{.mesh = std::move(*mesh), .tone_map = std::move(*tone_map)};
}

core::Result<gpu::Sampler> create_material_sampler(gpu::Device& device) {
    return device.create_sampler({.max_anisotropy = 8.0f, .debug_name = "materials"});
}

} // namespace bytee::render::detail
