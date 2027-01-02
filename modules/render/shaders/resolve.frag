#version 460
#extension GL_GOOGLE_include_directive : require
#include "bytee/bindless.glsl"
#include "light_format.glsl"
#include "samples.glsl"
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

const float k_nothing = 1e10; // how far it is to where nothing is: k_nothing_distance

void main() {
    const ivec2 pixel = ivec2(gl_FragCoord.xy);
    vec3 sum = vec3(0.0);
    float straight = 0.0; // mesh_main.glsl
    float nearest = 0.0; // reverse-Z: the largest
    for (int i = 0; i < pc.sample_count; ++i) {
        const vec4 stored = load_sample(pc.light, pixel, i, pc.sample_count);
        const vec3 light = stored.rgb;
        const float depth = load_sample(pc.depth, pixel, i, pc.sample_count).r;
        // Averaged as it will look, not as light: one very bright sample would outweigh the others, and edges
        // be jagged.
        const float peak = peak_of(light) * pc.exposure;
        sum += light * (compress_peak(peak) / max(peak, 1e-6));
        nearest = max(nearest, depth);
        straight += stored.a;
    }
    const vec3 mean = sum / float(pc.sample_count);
    const float peak = peak_of(mean) * pc.exposure;
    out_light = vec4(storable(mean * (expand_peak(peak) / max(peak, 1e-6))), straight / float(pc.sample_count));
    out_distance = nearest > 0.0 ? min(pc.z_near / nearest, k_nothing) : k_nothing;
}
