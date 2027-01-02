#pragma once

// Data the shaders read, as they read it. They declare the same structs (scalar layout): shaders/scene.glsl, those of
// vertices vertex_types.glsl, of the sky sky_types.glsl, of skinning skin.comp.

#include <bytee/math/mat.hpp>
#include <bytee/math/transform.hpp>
#include <bytee/math/vec.hpp>
#include <bytee/render/object.hpp>

#include <array>
#include <cstdint>

namespace bytee::render::detail {

// Everything of a vertex but its position.
struct GpuVertexAttributes {
    std::uint32_t normal = 0;  // octahedral, 2 x 16 bits
    std::uint32_t tangent = 0; // the same, and the bitangent's sign in one bit
    math::Vec2 uv;
};
static_assert(sizeof(GpuVertexAttributes) == 16);

struct GpuInstance {
    math::Transform transform;
    std::uint32_t material = 0;
    std::uint32_t tint = 0; // square roots, 4 x 8 bits
};
static_assert(sizeof(GpuInstance) == 48);

struct GpuSkinVertex {
    std::array<std::uint16_t, 4> joints{};
    std::array<std::uint16_t, 4> weights{}; // of 65535
};
static_assert(sizeof(GpuSkinVertex) == 16);

struct GpuJoint { // a matrix without its last row
    std::array<math::Vec4, 3> rows;
};
static_assert(sizeof(GpuJoint) == 48);

struct GpuMaterial {
    math::Vec3 base_color;
    float roughness = 0.0f;
    math::Vec3 emissive;
    float metallic = 0.0f;
    float normal_strength = 0.0f;
    std::uint32_t base_color_texture = 0; // bindless indices
    std::uint32_t metallic_roughness_texture = 0;
    std::uint32_t normal_texture = 0;
    std::uint32_t emissive_texture = 0;
    float opacity = 1.0f;
    float alpha_cutoff = 0.0f;
    std::array<math::Vec4, 4> parameters;
    float max_offset = 0.0f;
};
static_assert(sizeof(GpuMaterial) == 128);

// How shaders find an instance: which list it is in (the frame's own, or a static group's) and where. Packed in 32
// bits.
inline constexpr std::uint32_t k_instance_index_bits = 20;
inline constexpr std::uint32_t k_max_instances = 1u << k_instance_index_bits;
inline constexpr std::uint32_t k_max_instance_lists = 1u << (32 - k_instance_index_bits);
inline constexpr std::uint32_t k_frame_instances = 0; // the first list

[[nodiscard]] constexpr std::uint32_t instance_ref(std::uint32_t list, std::uint32_t index) noexcept {
    return (list << k_instance_index_bits) | index;
}

struct GpuCascade { // see Cascade
    math::Mat4 world_to_shadow;
    float blend_start = 0.0f;
    float end = 0.0f;
    float texel_size = 0.0f;
};
static_assert(sizeof(GpuCascade) == 76);

struct GpuLightShadow { // see LightShadowMap
    math::Mat4 world_to_shadow;
    float texel_size = 0.0f;
};
static_assert(sizeof(GpuLightShadow) == 68);

enum class SkyKind : std::uint32_t { Plain, Air, Texture }; // k_sky_... in the shaders

struct GpuSky {
    math::Vec3 color;
    float intensity = 1.0f;
    math::Vec3 to_sun;
    float haze = 0.0f;
    math::Vec3 sun_light;
    SkyKind kind = SkyKind::Plain;
    std::uint32_t texture = 0; // bindless indices
    std::uint32_t sampler = 0;
};
static_assert(sizeof(GpuSky) == 56);

inline constexpr std::uint64_t k_sky_light_size = 11 * sizeof(math::Vec3); // SkyLight, which only the GPU knows

// What the shaders know about a picture. Shadow maps need no lights and no sky.
struct GpuView {
    math::Mat4 view_projection;
    std::uint64_t visible = 0; // device addresses
    std::uint64_t instance_lists = 0;
    std::uint64_t materials = 0;
    std::uint64_t cascades = 0; // GpuCascade
    std::uint64_t sky = 0;      // GpuSky
    std::uint64_t sky_light = 0;
    std::uint64_t lights = 0;        // GpuLight
    std::uint64_t light_grid = 0;    // GpuLightGrid
    std::uint64_t light_shadows = 0; // GpuLightShadow
    math::Vec2 picture_size;
    math::Vec3 camera_position;
    std::uint32_t material_sampler = 0; // bindless index
    std::uint32_t cascade_count = 0;    // 0: the sun casts no shadows
    std::uint32_t shadow_sampler = 0;
    float near_depth = 0.0f;
    std::uint32_t light_count = 0;
    std::uint32_t sample_count = 0;
    float time = 0.0f;
};
static_assert(sizeof(GpuView) == 184);

struct GpuDraw { // push constants
    std::uint64_t view = 0;
    std::uint64_t positions = 0;
    std::uint64_t attributes = 0;
    std::uint32_t shadow_map = 0; // bindless indices
    std::uint32_t light_shadow_map = 0;
};
static_assert(sizeof(GpuDraw) == 32);

[[nodiscard]] std::uint32_t pack_direction(math::Vec3 direction) noexcept; // unit length
[[nodiscard]] std::uint32_t pack_tangent(math::Vec4 tangent) noexcept;     // w: 1 or -1
[[nodiscard]] GpuJoint to_gpu(const math::Mat4& joint) noexcept;
[[nodiscard]] GpuInstance to_instance(const Object& object, std::uint32_t material_slot) noexcept;
[[nodiscard]] std::uint32_t pack_tint(math::Vec4 tint) noexcept; // clamped to 0..1

} // namespace bytee::render::detail
