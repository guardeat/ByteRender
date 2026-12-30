#include "pipelines.hpp"

#include "fullscreen.vert.hpp"
#include "lines.frag.hpp"
#include "lines.vert.hpp"
#include "mesh.frag.hpp"
#include "mesh.vert.hpp"
#include "scene_pass.hpp"
#include "skin.comp.hpp"
#include "tone_map.frag.hpp"

#include <span>
#include <utility>

namespace bytee::render::detail {

namespace {

core::Result<gpu::GraphicsPipeline> create_mesh_pipeline(gpu::Device& device, MeshVariant variant) {
    const bool mirrored = variant == MeshVariant::Mirrored;
    return device.create_graphics_pipeline({.vertex = {.spirv = shaders::mesh_vert},
                                            .fragment = {.spirv = shaders::mesh_frag},
                                            .color_formats = std::span{&k_light_format, 1},
                                            .depth_format = k_depth_format,
                                            .cull = mirrored ? gpu::CullMode::Front : gpu::CullMode::Back,
                                            .depth = {.test = true, .write = true},
                                            .debug_name = mirrored ? "mesh, mirrored" : "mesh"});
}

} // namespace

core::Result<Pipelines> create_pipelines(gpu::Device& device, gpu::Format target_format) {
    Pipelines pipelines;
    for (std::uint32_t i = 0; i < k_mesh_variant_count; ++i) {
        core::Result<gpu::GraphicsPipeline> mesh = create_mesh_pipeline(device, static_cast<MeshVariant>(i));
        if (!mesh) {
            return std::move(mesh).error();
        }
        pipelines.mesh[i] = std::move(*mesh);
    }
    core::Result<gpu::GraphicsPipeline> tone_map =
        device.create_graphics_pipeline({.vertex = {.spirv = shaders::fullscreen_vert},
                                         .fragment = {.spirv = shaders::tone_map_frag},
                                         .color_formats = std::span{&target_format, 1},
                                         .debug_name = "tone map"});
    if (!tone_map) {
        return std::move(tone_map).error();
    }
    pipelines.tone_map = std::move(*tone_map);
    core::Result<gpu::GraphicsPipeline> lines =
        device.create_graphics_pipeline({.vertex = {.spirv = shaders::lines_vert},
                                         .fragment = {.spirv = shaders::lines_frag},
                                         .color_formats = std::span{&target_format, 1},
                                         .topology = gpu::PrimitiveTopology::LineList,
                                         .blend = gpu::BlendMode::AlphaBlend,
                                         .debug_name = "lines"});
    if (!lines) {
        return std::move(lines).error();
    }
    pipelines.lines = std::move(*lines);
    core::Result<gpu::ComputePipeline> skin =
        device.create_compute_pipeline({.shader = {.spirv = shaders::skin_comp}, .debug_name = "skin"});
    if (!skin) {
        return std::move(skin).error();
    }
    pipelines.skin = std::move(*skin);
    return pipelines;
}

core::Result<gpu::Sampler> create_material_sampler(gpu::Device& device) {
    return device.create_sampler({.max_anisotropy = 8.0f, .debug_name = "materials"});
}

} // namespace bytee::render::detail
