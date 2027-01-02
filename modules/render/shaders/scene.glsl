// Data every shader of the scene reads. The structs match src/gpu_types.hpp (scalar layout).
#ifndef BYTEE_RENDER_SCENE_GLSL
#define BYTEE_RENDER_SCENE_GLSL

#include "lights.glsl"
#include "sky_types.glsl"
#include "vertex_types.glsl"

struct Instance {
    vec3 translation;
    vec4 rotation; // quaternion
    vec3 scale;
    uint material;
    uint tint; // square roots, 4 x 8 bits
};

struct Material {
    vec3 base_color;
    float roughness;
    vec3 emissive;
    float metallic;
    float normal_strength;
    uint base_color_texture;
    uint metallic_roughness_texture;
    uint normal_texture;
    uint emissive_texture;
    float opacity;
    float alpha_cutoff;
    vec4 parameters[4];
    float max_offset;
};

struct Cascade {
    mat4 world_to_shadow;
    float blend_start; // distances along the view direction
    float end;
    float texel_size; // world units
};

layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Cascades { Cascade at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Instances { Instance at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Indices { uint at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer InstanceLists { Instances at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Materials { Material at[]; };

layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer View {
    mat4 view_projection;
    Indices visible;             // references to what this view shows
    InstanceLists instance_lists; // the frame's own, then one per static group
    Materials materials;
    Cascades cascades;
    SkyData sky;
    SkyLightData sky_light;
    Lights lights;
    LightGrid light_grid;
    LightShadows light_shadows;
    vec2 picture_size;
    vec3 camera_position;
    uint material_sampler;
    uint cascade_count; // 0: the sun casts no shadows
    uint shadow_sampler;
    float near_depth;
    uint light_count;
    uint sample_count;
    float time;
};

layout(push_constant, scalar) uniform PushConstants {
    View view;
    Positions positions;
    Attributes attributes;
    uint shadow_map;
    uint light_shadow_map;
} pc;

const uint k_instance_index_bits = 20; // of a reference; the others say in which list

Instance visible_instance(uint place) {
    const uint ref = pc.view.visible.at[place];
    return pc.view.instance_lists.at[ref >> k_instance_index_bits].at[ref & ((1u << k_instance_index_bits) - 1u)];
}

#endif
