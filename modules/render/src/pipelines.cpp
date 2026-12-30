#include "pipelines.hpp"

#include "fullscreen.vert.hpp"
#include "keep.hpp"
#include "lines.frag.hpp"
#include "lines.vert.hpp"
#include "mesh.frag.hpp"
#include "mesh.vert.hpp"
#include "scene_pass.hpp"
#include "shadow.vert.hpp"
#include "shadow_pass.hpp"
#include "skin.comp.hpp"
#include "sky.frag.hpp"
#include "sky.vert.hpp"
#include "sky_light.comp.hpp"
#include "tone_map.frag.hpp"

#include <span>
#include <utility>

namespace bytee::render::detail {

namespace {

gpu::CullMode cull_mode(MeshVariant variant) noexcept {
    return variant == MeshVariant::Mirrored ? gpu::CullMode::Front : gpu::CullMode::Back;
}

core::Result<gpu::GraphicsPipeline> create_mesh_pipeline(gpu::Device& device, MeshVariant variant,
                                                         std::uint32_t sample_count) {
    return device.create_graphics_pipeline({.vertex = {.spirv = shaders::mesh_vert},
                                            .fragment = {.spirv = shaders::mesh_frag},
                                            .color_formats = std::span{&k_light_format, 1},
                                            .depth_format = k_depth_format,
                                            .cull = cull_mode(variant),
                                            .depth = {.test = true, .write = true},
                                            .sample_count = sample_count,
                                            .debug_name = "mesh"});
}

core::Result<gpu::GraphicsPipeline> create_shadow_pipeline(gpu::Device& device, MeshVariant variant) {
    return device.create_graphics_pipeline(
        {.vertex = {.spirv = shaders::shadow_vert},
         .depth_format = k_shadow_format,
         .cull = cull_mode(variant),
         .depth = {.test = true, .write = true, .bias = {.constant = 8.0f, .slope = 2.0f}, .clamp = true},
         .debug_name = "sun shadow"});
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

core::Result<gpu::GraphicsPipeline> create_sky_pipeline(gpu::Device& device, std::uint32_t sample_count) {
    return device.create_graphics_pipeline(
        {.vertex = {.spirv = shaders::sky_vert},
         .fragment = {.spirv = shaders::sky_frag},
         .color_formats = std::span{&k_light_format, 1},
         .depth_format = k_depth_format,
         .depth = {.test = true, .compare = gpu::CompareOp::GreaterOrEqual}, // where there is nothing
         .sample_count = sample_count,
         .debug_name = "sky"});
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
        const auto variant = static_cast<MeshVariant>(i);
        BYTEE_TRY(keep(pipelines.mesh[i], create_mesh_pipeline(device, variant, sample_count)));
        BYTEE_TRY(keep(pipelines.shadow[i], create_shadow_pipeline(device, variant)));
    }
    BYTEE_TRY(keep(pipelines.sky, create_sky_pipeline(device, sample_count)));
    BYTEE_TRY(keep(pipelines.sky_light, device.create_compute_pipeline({.shader = {.spirv = shaders::sky_light_comp},
                                                                        .debug_name = "sky light"})));
    BYTEE_TRY(keep(pipelines.tone_map, create_tone_map_pipeline(device, target_format)));
    BYTEE_TRY(keep(pipelines.lines, create_line_pipeline(device, target_format)));
    BYTEE_TRY(keep(pipelines.skin,
                   device.create_compute_pipeline({.shader = {.spirv = shaders::skin_comp}, .debug_name = "skin"})));
    return pipelines;
}

core::Result<Samplers> create_samplers(gpu::Device& device) {
    Samplers samplers;
    BYTEE_TRY(keep(samplers.material, device.create_sampler({.max_anisotropy = 8.0f, .debug_name = "materials"})));
    BYTEE_TRY(
        keep(samplers.shadow, device.create_sampler({.address_u = gpu::AddressMode::ClampToEdge,
                                                     .address_v = gpu::AddressMode::ClampToEdge,
                                                     // Lit: at least as near to the sun as what the shadow map shows.
                                                     .compare = gpu::CompareOp::GreaterOrEqual,
                                                     .debug_name = "sun shadows"})));
    return samplers;
}

} // namespace bytee::render::detail
