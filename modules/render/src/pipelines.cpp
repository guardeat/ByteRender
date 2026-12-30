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

core::Result<gpu::GraphicsPipeline> create_mesh_pipeline(gpu::Device& device, MeshVariant variant,
                                                         std::uint32_t sample_count) {
    const bool mirrored = variant == MeshVariant::Mirrored;
    return device.create_graphics_pipeline({.vertex = {.spirv = shaders::mesh_vert},
                                            .fragment = {.spirv = shaders::mesh_frag},
                                            .color_formats = std::span{&k_light_format, 1},
                                            .depth_format = k_depth_format,
                                            .cull = mirrored ? gpu::CullMode::Front : gpu::CullMode::Back,
                                            .depth = {.test = true, .write = true},
                                            .sample_count = sample_count,
                                            .debug_name = mirrored ? "mesh, mirrored" : "mesh"});
}

core::Result<gpu::GraphicsPipeline> create_tone_map_pipeline(gpu::Device& device, gpu::Format target_format) {
    return device.create_graphics_pipeline({.vertex = {.spirv = shaders::fullscreen_vert},
                                            .fragment = {.spirv = shaders::tone_map_frag},
                                            .color_formats = std::span{&target_format, 1},
                                            .debug_name = "tone map"});
}

core::Result<gpu::GraphicsPipeline> create_line_pipeline(gpu::Device& device, gpu::Format target_format) {
    return device.create_graphics_pipeline({.vertex = {.spirv = shaders::lines_vert},
                                            .fragment = {.spirv = shaders::lines_frag},
                                            .color_formats = std::span{&target_format, 1},
                                            .topology = gpu::PrimitiveTopology::LineList,
                                            .blend = gpu::BlendMode::AlphaBlend,
                                            .debug_name = "lines"});
}

template <class Pipeline_>
core::Result<void> keep(Pipeline_& place, core::Result<Pipeline_> created) {
    if (!created) {
        return std::move(created).error();
    }
    place = std::move(*created);
    return {};
}

// Whether the GPU can draw with so many samples: better to know now than at the first frame.
core::Result<void> check_sample_count(gpu::Device& device, std::uint32_t sample_count) {
    for (const gpu::Format format : {k_light_format, k_depth_format}) {
        const gpu::TextureUsage usage = gpu::is_depth_format(format) ? gpu::TextureUsage::DepthStencilAttachment
                                                                     : gpu::TextureUsage::ColorAttachment;
        const core::Result<gpu::Texture> texture = device.create_texture(
            {.extent = {.width = 1, .height = 1}, .sample_count = sample_count, .format = format, .usage = usage});
        if (!texture) {
            return core::make_error(texture.error().code(),
                                    "create_renderer: no pictures with {} samples per pixel: {}", sample_count,
                                    texture.error().message());
        }
    }
    return {};
}

} // namespace

core::Result<Pipelines> create_pipelines(gpu::Device& device, gpu::Format target_format, std::uint32_t sample_count) {
    BYTEE_TRY(check_sample_count(device, sample_count));
    Pipelines pipelines;
    for (std::uint32_t i = 0; i < k_mesh_variant_count; ++i) {
        BYTEE_TRY(keep(pipelines.mesh[i], create_mesh_pipeline(device, static_cast<MeshVariant>(i), sample_count)));
    }
    BYTEE_TRY(keep(pipelines.tone_map, create_tone_map_pipeline(device, target_format)));
    BYTEE_TRY(keep(pipelines.lines, create_line_pipeline(device, target_format)));
    BYTEE_TRY(keep(pipelines.skin,
                   device.create_compute_pipeline({.shader = {.spirv = shaders::skin_comp}, .debug_name = "skin"})));
    return pipelines;
}

core::Result<gpu::Sampler> create_material_sampler(gpu::Device& device) {
    return device.create_sampler({.max_anisotropy = 8.0f, .debug_name = "materials"});
}

} // namespace bytee::render::detail
