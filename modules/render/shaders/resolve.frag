#version 460
#extension GL_GOOGLE_include_directive : require
#include "bytee/bindless.glsl"
#include "tone_curve.glsl"

layout(push_constant) uniform PushConstants {
    uint light;
    uint depth;
    int sample_count;
    float exposure;
    float z_near;
} pc;

layout(location = 0) out vec4 out_light;
layout(location = 1) out float out_distance;

const float k_nothing = 1e10; // how far it is to where nothing is

void main() {
    const ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec3 sum = vec3(0.0);
    float nearest = 0.0; // reverse-Z: the largest
    for (int i = 0; i < pc.sample_count; ++i) {
        const bool single = pc.sample_count == 1;
        const vec3 light = single ? texelFetch(bytee_textures_2d[pc.light], pixel, 0).rgb
                                  : bytee_load_2d_ms(pc.light, pixel, i).rgb;
        const float depth = single ? texelFetch(bytee_textures_2d[pc.depth], pixel, 0).r
                                   : bytee_load_2d_ms(pc.depth, pixel, i).r;
        // Averaged as it will look, not as light: one very bright sample would outweigh the others, and edges be jagged.
        const float peak = peak_of(light) * pc.exposure;
        sum += light * (compress_peak(peak) / max(peak, 1e-6));
        nearest = max(nearest, depth);
    }
    const vec3 mean = sum / float(pc.sample_count);
    const float peak = peak_of(mean) * pc.exposure;
    out_light = vec4(mean * (expand_peak(peak) / max(peak, 1e-6)), 1.0);
    out_distance = nearest > 0.0 ? min(pc.z_near / nearest, k_nothing) : k_nothing;
}
