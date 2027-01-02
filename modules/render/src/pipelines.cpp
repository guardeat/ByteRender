#include "pipelines.hpp"

#include "bloom_down.frag.hpp"
#include "bloom_up.frag.hpp"
#include "fullscreen.vert.hpp"
#include "lines.frag.hpp"
#include "lines.vert.hpp"
#include "resolve.frag.hpp"
#include "resolve_pass.hpp"
#include "scene_pass.hpp"
#include "skin.comp.hpp"
#include "sky.frag.hpp"
#include "sky.vert.hpp"
#include "sky_light.comp.hpp"
#include "tone_map.frag.hpp"

#include <bytee/render/detail/keep.hpp>

#include <array>
#include <span>
#include <utility>

namespace bytee::render::detail {

namespace {

constexpr float k_anisotropy = 8.0f; // textures stay sharp when seen at a slant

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

core::Result<Pipelines> create_pipelines(gpu::Device& device, const RendererDesc& desc) {
    const std::uint32_t sample_count = desc.sample_count;
    BYTEE_TRY(check_sample_count(device, sample_count));
    Pipelines pipelines;
    BYTEE_TRY(keep(pipelines.mesh, create_mesh_pipelines(device, desc.surfaces, sample_count)));
    BYTEE_TRY(keep(pipelines.sky, create_sky_pipeline(device, sample_count)));
    BYTEE_TRY(keep(pipelines.sky_light, device.create_compute_pipeline({.shader = {.spirv = shaders::sky_light_comp},
                                                                        .debug_name = "sky light"})));
    BYTEE_TRY(keep(pipelines.resolve, create_resolve_pipeline(device)));
    BYTEE_TRY(keep(pipelines.bloom_down, create_bloom_pipeline(device, shaders::bloom_down_frag)));
    BYTEE_TRY(keep(pipelines.bloom_up, create_bloom_pipeline(device, shaders::bloom_up_frag)));
    BYTEE_TRY(keep(pipelines.tone_map, create_tone_map_pipeline(device, desc.target_format)));
    BYTEE_TRY(keep(pipelines.lines, create_line_pipeline(device, desc.target_format)));
    BYTEE_TRY(keep(pipelines.skin,
                   device.create_compute_pipeline({.shader = {.spirv = shaders::skin_comp}, .debug_name = "skin"})));
    return pipelines;
}

core::Result<Samplers> create_samplers(gpu::Device& device) {
    Samplers samplers;
    // Costly on GPUs that are only software, and Mesa's (lavapipe) gets it wrong: textures come out black.
    const float anisotropy = device.adapter().type == gpu::AdapterType::Cpu ? 1.0f : k_anisotropy;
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
