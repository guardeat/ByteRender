#version 460
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_scalar_block_layout : require
#include "bytee/bindless.glsl"

layout(push_constant, scalar) uniform PushConstants {
    vec3 factor;
    vec3 offset;
    float per_distance;
    uint light;
    uint distance;
} pc;

layout(location = 0) out vec4 out_light;

void main() {
    const ivec2 pixel = ivec2(gl_FragCoord.xy);
    const vec3 light = texelFetch(bytee_textures_2d[pc.light], pixel, 0).rgb;
    const float distance = texelFetch(bytee_textures_2d[pc.distance], pixel, 0).r;
    out_light = vec4(light * pc.factor + pc.offset + min(distance, 1000.0) * pc.per_distance, 1.0);
}
