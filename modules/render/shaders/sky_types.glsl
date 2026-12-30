// The sky as src/gpu_types.hpp has it (scalar layout).
#ifndef BYTEE_RENDER_SKY_TYPES_GLSL
#define BYTEE_RENDER_SKY_TYPES_GLSL
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_scalar_block_layout : require

const uint k_sky_plain = 0;   // the same color everywhere
const uint k_sky_air = 1;     // computed from the sun
const uint k_sky_texture = 2; // a cube texture

struct Sky {
    vec3 color; // plain: of the sky; air: of the ground
    float intensity;
    vec3 to_sun;
    float haze;
    vec3 sun_light; // color times intensity, before the air dims it
    uint kind;
    uint texture_index;
    uint sampler_index;
};

// What the sky does to the world, computed once per frame from the sky itself (sky_light.comp).
struct SkyLight {
    vec3 sun_light; // what arrives on the ground
    // Moments of the light L(d) over all directions d: enough for the light on a matte surface, whichever way it faces.
    vec3 average;    // of L
    vec3 linear[3];  // of L * d.x, d.y, d.z
    vec3 squares[6]; // of L * d.x * d.x, d.y * d.y, d.z * d.z, d.x * d.y, d.y * d.z, d.z * d.x
};

layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer SkyData { Sky sky; };
layout(buffer_reference, scalar, buffer_reference_align = 4) buffer SkyLightData { SkyLight light; };

#endif
