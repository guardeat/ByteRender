// Data every shader of the scene reads. The structs match src/gpu_types.hpp (scalar layout).
#ifndef BYTEE_RENDER_SCENE_GLSL
#define BYTEE_RENDER_SCENE_GLSL

#extension GL_EXT_buffer_reference : require
#extension GL_EXT_scalar_block_layout : require
#extension GL_EXT_shader_explicit_arithmetic_types_int64 : require

struct VertexAttributes {
    uint normal;  // octahedral, 2 x 16 bits
    uint tangent; // the same; the lowest bit of the upper half is set if the bitangent is turned around
    vec2 uv;
};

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
};

layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Positions { vec3 at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Attributes { VertexAttributes at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Instances { Instance at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Indices { uint at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer InstanceLists { Instances at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Materials { Material at[]; };

layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer View {
    mat4 view_projection;
    Indices visible;             // what this view shows: list (12 bits) and place in it (20 bits)
    InstanceLists instance_lists; // the frame's own, then one per static group
    Materials materials;
    vec3 camera_position;
    uint material_sampler;
    vec3 to_sun;
    vec3 sun_light;   // color times intensity
    vec3 environment; // light from all around
};

layout(push_constant, scalar) uniform PushConstants {
    View view;
    Positions positions;
    Attributes attributes;
} pc;

Instance visible_instance(uint place) {
    const uint ref = pc.view.visible.at[place];
    return pc.view.instance_lists.at[ref >> 20].at[ref & 0xFFFFFu];
}

#endif
