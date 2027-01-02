#include "mesh_pipelines.hpp"

#include "mesh.frag.hpp"
#include "mesh.vert.hpp"
#include "mesh_draw.hpp"
#include "mesh_masked.frag.hpp"
#include "mesh_transparent.frag.hpp"
#include "scene_pass.hpp"
#include "shadow.vert.hpp"
#include "shadow_masked.frag.hpp"
#include "shadow_masked.vert.hpp"
#include "shadow_pass.hpp"

#include <bytee/render/detail/keep.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace bytee::render::detail {

namespace {

using Shader = std::span<const std::uint32_t>;

constexpr gpu::DepthBias k_shadow_bias{.constant = 8.0f, .slope = 2.0f}; // lit surfaces do not shadow themselves

// What a surface is drawn with.
struct SurfaceShaders {
    Shader vertex;
    Shader opaque;
    Shader masked;
    Shader transparent;
    Shader shadow_vertex;
    Shader masked_shadow_vertex;
    Shader masked_shadow;
};

constexpr SurfaceShaders k_plain_shaders{.vertex = shaders::mesh_vert,
                                         .opaque = shaders::mesh_frag,
                                         .masked = shaders::mesh_masked_frag,
                                         .transparent = shaders::mesh_transparent_frag,
                                         .shadow_vertex = shaders::shadow_vert,
                                         .masked_shadow_vertex = shaders::shadow_masked_vert,
                                         .masked_shadow = shaders::shadow_masked_frag};

SurfaceShaders shaders_of(const Surface& surface) noexcept {
    const Shader vertex = surface.moves_vertices() ? surface.vertex : Shader{shaders::mesh_vert};
    return {.vertex = vertex,
            .opaque = surface.opaque,
            .masked = surface.masked,
            .transparent = surface.transparent,
            .shadow_vertex = surface.moves_vertices() ? surface.shadow_vertex : Shader{shaders::shadow_vert},
            .masked_shadow_vertex = vertex, // the function may look at anything
            .masked_shadow = surface.shadow};
}

gpu::CullMode cull_mode(DrawnSides sides) noexcept {
    switch (sides) {
    case DrawnSides::Front: return gpu::CullMode::Back;
    case DrawnSides::Back: return gpu::CullMode::Front;
    case DrawnSides::Both: return gpu::CullMode::None;
    }
    return gpu::CullMode::None;
}

Shader fragment_shader(const SurfaceShaders& shaders, AlphaMode alpha) noexcept {
    switch (alpha) {
    case AlphaMode::Opaque: return shaders.opaque;
    case AlphaMode::Masked: return shaders.masked;
    case AlphaMode::Transparent: return shaders.transparent;
    }
    return shaders.opaque;
}

core::Result<gpu::GraphicsPipeline> create_scene_pipeline(gpu::Device& device, const SurfaceShaders& shaders,
                                                          MeshVariant variant, std::uint32_t sample_count) {
    const bool transparent = variant.alpha == AlphaMode::Transparent;
    return device.create_graphics_pipeline({.vertex = {.spirv = shaders.vertex},
                                            .fragment = {.spirv = fragment_shader(shaders, variant.alpha)},
                                            .color_formats = std::span{&k_light_format, 1},
                                            .depth_format = k_depth_format,
                                            .cull = cull_mode(variant.sides),
                                            .depth = {.test = true, .write = !transparent},
                                            .blend = transparent ? gpu::BlendMode::AlphaBlend : gpu::BlendMode::Opaque,
                                            .sample_count = sample_count,
                                            .alpha_to_coverage = variant.alpha == AlphaMode::Masked && sample_count > 1,
                                            .debug_name = "mesh"});
}

// What is nearer than the near plane still throws a shadow of the sun, but none of a light: that is the lamp itself.
enum class NearPlane : std::uint8_t { Clamps, Cuts };

core::Result<gpu::GraphicsPipeline> create_shadow_pipeline(gpu::Device& device, const SurfaceShaders& shaders,
                                                           MeshVariant variant, NearPlane near_plane) {
    const bool masked = variant.alpha == AlphaMode::Masked;
    return device.create_graphics_pipeline(
        {.vertex = {.spirv = masked ? shaders.masked_shadow_vertex : shaders.shadow_vertex},
         .fragment = {.spirv = masked ? shaders.masked_shadow : Shader{}},
         .depth_format = k_shadow_format,
         .cull = cull_mode(variant.sides),
         .depth = {.test = true, .write = true, .bias = k_shadow_bias, .clamp = near_plane == NearPlane::Clamps},
         .debug_name = near_plane == NearPlane::Clamps ? "sun shadow" : "light shadow"});
}

} // namespace

core::Result<MeshPipelines> create_mesh_pipelines(gpu::Device& device, const RendererDesc& desc) {
    const std::span<const Surface> surfaces = desc.surfaces;
    const bool lights_cast_shadows = desc.max_light_shadow_maps > 0;
    const std::size_t count = (surfaces.size() + 1) * k_variants_per_surface;
    MeshPipelines pipelines{.scene = std::vector<gpu::GraphicsPipeline>(count),
                            .sun_shadow = std::vector<gpu::GraphicsPipeline>(count),
                            .light_shadow = std::vector<gpu::GraphicsPipeline>(lights_cast_shadows ? count : 0)};
    for (std::size_t i = 0; i < count; ++i) {
        const MeshVariant variant = variant_at(i);
        const SurfaceShaders shaders =
            variant.surface == k_plain_surface ? k_plain_shaders : shaders_of(surfaces[variant.surface - 1]);
        BYTEE_TRY(keep(pipelines.scene[i], create_scene_pipeline(device, shaders, variant, desc.sample_count)));
        if (variant.alpha == AlphaMode::Transparent) {
            continue;
        }
        BYTEE_TRY(keep(pipelines.sun_shadow[i], create_shadow_pipeline(device, shaders, variant, NearPlane::Clamps)));
        if (lights_cast_shadows) {
            BYTEE_TRY(
                keep(pipelines.light_shadow[i], create_shadow_pipeline(device, shaders, variant, NearPlane::Cuts)));
        }
    }
    return pipelines;
}

} // namespace bytee::render::detail
