#version 460
#extension GL_GOOGLE_include_directive : require
#include "bytee/bindless.glsl"
#include "srgb.glsl"
#include "tone_curve.glsl"

layout(push_constant) uniform PushConstants {
    uint source;
    int sample_count;
    float exposure;
    uint encode_srgb; // the target's format does not do it
} pc;

layout(location = 0) out vec4 out_color;

// Colors up to 0.8 come out as they are, so what was painted is what is seen. Brighter ones keep their hue and slowly
// turn white.
vec3 tone_map(vec3 color) {
    const float k_desaturation = 0.15;
    const float peak = peak_of(color);
    if (peak <= k_start) {
        return color;
    }
    const float new_peak = compress_peak(peak);
    const float white = 1.0 - 1.0 / (k_desaturation * (peak - new_peak) + 1.0);
    return mix(color * (new_peak / peak), vec3(new_peak), white);
}

vec3 light_of_sample(ivec2 pixel, int index) {
    return pc.sample_count == 1 ? texelFetch(bytee_textures_2d[pc.source], pixel, 0).rgb
                                : bytee_load_2d_ms(pc.source, pixel, index).rgb;
}

void main() {
    // Each sample by itself: averaged as light, one very bright sample would outweigh the others and its edges be
    // jagged.
    vec3 color = vec3(0.0);
    for (int i = 0; i < pc.sample_count; ++i) {
        color += tone_map(light_of_sample(ivec2(gl_FragCoord.xy), i) * pc.exposure);
    }
    color /= float(pc.sample_count);
    out_color = vec4(pc.encode_srgb != 0 ? to_srgb(color) : color, 1.0);
}
