#include "pipelines.hpp"

#include "bloom_down.frag.hpp"
#include "bloom_up.frag.hpp"
#include "fullscreen.vert.hpp"
#include "keep.hpp"
#include "lines.frag.hpp"
#include "lines.vert.hpp"
#include "mesh.frag.hpp"
#include "mesh.vert.hpp"
#include "mesh_masked.frag.hpp"
#include "mesh_transparent.frag.hpp"
#include "resolve.frag.hpp"
#include "resolve_pass.hpp"
#include "scene_pass.hpp"
#include "shadow.vert.hpp"
#include "shadow_masked.frag.hpp"
#include "shadow_masked.vert.hpp"
#include "shadow_pass.hpp"
#include "skin.comp.hpp"
#include "sky.frag.hpp"
#include "sky.vert.hpp"
#include "sky_light.comp.hpp"
#include "tone_map.frag.hpp"

#include <array>
#include <span>
#include <utility>

namespace bytee::render::detail {

namespace {

gpu::CullMode cull_mode(DrawnSides sides) noexcept {
    switch (sides) {
    case DrawnSides::Front: return gpu::CullMode::Back;
    case DrawnSides::Back: return gpu::CullMode::Front;
    case DrawnSides::Both: return gpu::CullMode::None;
    }
    return gpu::CullMode::None;
}

std::span<const std::uint32_t> mesh_fragment_shader(AlphaMode alpha) noexcept {
    switch (alpha) {
    case AlphaMode::Opaque: return shaders::mesh_frag;
    case AlphaMode::Masked: return shaders::mesh_masked_frag;
    case AlphaMode::Transparent: return shaders::mesh_transparent_frag;
    }
    return shaders::mesh_frag;
}

core::Result<gpu::GraphicsPipeline> create_mesh_pipeline(gpu::Device& device, MeshVariant variant,
                                                         std::uint32_t sample_count) {
    const bool transparent = variant.alpha == AlphaMode::Transparent;
    return device.create_graphics_pipeline({.vertex = {.spirv = shaders::mesh_vert},
                                            .fragment = {.spirv = mesh_fragment_shader(variant.alpha)},
                                            .color_formats = std::span{&k_light_format, 1},
                                            .depth_format = k_depth_format,
                                            .cull = cull_mode(variant.sides),
                                            .depth = {.test = true, .write = !transparent},
                                            .blend = transparent ? gpu::BlendMode::AlphaBlend : gpu::BlendMode::Opaque,
                                            .sample_count = sample_count,
                                            .alpha_to_coverage = variant.alpha == AlphaMode::Masked && sample_count > 1,
                                            .debug_name = "mesh"});
}

core::Result<gpu::GraphicsPipeline> create_shadow_pipeline(gpu::Device& device, MeshVariant variant) {
    const bool masked = variant.alpha == AlphaMode::Masked;
    return device.create_graphics_pipeline(
        {.vertex = {.spirv = masked ? std::span<const std::uint32_t>{shaders::shadow_masked_vert}
                                    : std::span<const std::uint32_t>{shaders::shadow_vert}},
         .fragment = {.spirv = masked ? std::span<const std::uint32_t>{shaders::shadow_masked_frag}
                                      : std::span<const std::uint32_t>{}},
         .depth_format = k_shadow_format,
         .cull = cull_mode(variant.sides),
         .depth = {.test = true, .write = true, .bias = {.constant = 8.0f, .slope = 2.0f}, .clamp = true},
         .debug_name = "sun shadow"});
}

core::Result<void> create_mesh_pipelines(gpu::Device& device, std::uint32_t sample_count, Pipelines& pipelines) {
    for (const AlphaMode alpha : {AlphaMode::Opaque, AlphaMode::Masked, AlphaMode::Transparent}) {
        for (const DrawnSides sides : {DrawnSides::Front, DrawnSides::Back, DrawnSides::Both}) {
            const MeshVariant variant{.alpha = alpha, .sides = sides};
            BYTEE_TRY(keep(pipelines.mesh[variant.index()], create_mesh_pipeline(device, variant, sample_count)));
            if (alpha != AlphaMode::Transparent) {
                BYTEE_TRY(keep(pipelines.shadow[variant.index()], create_shadow_pipeline(device, variant)));
            }
        }
    }
    return {};
}

core::Result<gpu::GraphicsPipeline> create_tone_map_pipeline(gpu::Device& device, gpu::Format target_format) {
    return device.create_graphics_pipeline({.vertex = {.spirv = shaders::fullscreen_vert},
                                            .fragment = {.spirv = shaders::tone_map_frag},
                                            .color_formats = std::span{&target_format, 1},
                                            .debug_name = "tone map"});
}

core::Result<gpu::GraphicsPipeline> create_resolve_pipeline(gpu::Device& device) {
    return device.create_graphics_pipeline({.vertex = {.spirv = shaders::fullscreen_vert},
                                            .fragment = {.spirv = shaders::resolve_frag},
                                            .color_formats = std::array{k_light_format, k_distance_format},
                                            .debug_name = "resolve"});
}

core::Result<gpu::GraphicsPipeline> create_bloom_pipeline(gpu::Device& device, std::span<const std::uint32_t> shader) {
    return device.create_graphics_pipeline({.vertex = {.spirv = shaders::fullscreen_vert},
                                            .fragment = {.spirv = shader},
                                            .color_formats = std::span{&k_light_format, 1},
                                            .debug_name = "bloom"});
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
    BYTEE_TRY(create_mesh_pipelines(device, sample_count, pipelines));
    BYTEE_TRY(keep(pipelines.sky, create_sky_pipeline(device, sample_count)));
    BYTEE_TRY(keep(pipelines.sky_light, device.create_compute_pipeline({.shader = {.spirv = shaders::sky_light_comp},
                                                                        .debug_name = "sky light"})));
    BYTEE_TRY(keep(pipelines.resolve, create_resolve_pipeline(device)));
    BYTEE_TRY(keep(pipelines.bloom_down, create_bloom_pipeline(device, shaders::bloom_down_frag)));
    BYTEE_TRY(keep(pipelines.bloom_up, create_bloom_pipeline(device, shaders::bloom_up_frag)));
    BYTEE_TRY(keep(pipelines.tone_map, create_tone_map_pipeline(device, target_format)));
    BYTEE_TRY(keep(pipelines.lines, create_line_pipeline(device, target_format)));
    BYTEE_TRY(keep(pipelines.skin,
                   device.create_compute_pipeline({.shader = {.spirv = shaders::skin_comp}, .debug_name = "skin"})));
    return pipelines;
}

core::Result<Samplers> create_samplers(gpu::Device& device) {
    Samplers samplers;
    // Costly on GPUs that are only software, and Mesa's (lavapipe) gets it wrong: textures come out black.
    const float anisotropy = device.adapter().type == gpu::AdapterType::Cpu ? 1.0f : 8.0f;
    BYTEE_TRY(
        keep(samplers.material, device.create_sampler({.max_anisotropy = anisotropy, .debug_name = "materials"})));
    BYTEE_TRY(
        keep(samplers.shadow, device.create_sampler({.address_u = gpu::AddressMode::ClampToEdge,
                                                     .address_v = gpu::AddressMode::ClampToEdge,
                                                     // Lit: at least as near to the sun as what the shadow map shows.
                                                     .compare = gpu::CompareOp::GreaterOrEqual,
                                                     .debug_name = "sun shadows"})));
    BYTEE_TRY(keep(samplers.picture, device.create_sampler({.address_u = gpu::AddressMode::ClampToEdge,
                                                            .address_v = gpu::AddressMode::ClampToEdge,
                                                            .debug_name = "pictures"})));
    return samplers;
}

} // namespace bytee::render::detail
