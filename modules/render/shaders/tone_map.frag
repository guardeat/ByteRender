#version 460
#extension GL_EXT_samplerless_texture_functions : require
#extension GL_GOOGLE_include_directive : require
#include "bytee/bindless.glsl"

layout(push_constant) uniform PushConstants {
    uint source;
    float exposure;
    uint encode_srgb; // the target's format does not do it
} pc;

layout(location = 0) out vec4 out_color;

// Colors up to 0.8 come out as they are, so what was painted is what is seen. Brighter ones approach 1 without reaching
// it, keep their hue and slowly turn white. After Khronos' "PBR Neutral" curve.
vec3 tone_map(vec3 color) {
    const float k_start = 0.8;
    const float k_desaturation = 0.15;
    const float peak = max(color.r, max(color.g, color.b));
    if (peak <= k_start) {
        return color;
    }
    const float room = 1.0 - k_start;
    const float new_peak = 1.0 - room * room / (peak - k_start + room);
    const float white = 1.0 - 1.0 / (k_desaturation * (peak - new_peak) + 1.0);
    return mix(color * (new_peak / peak), vec3(new_peak), white);
}

vec3 to_srgb(vec3 color) {
    return mix(1.055 * pow(color, vec3(1.0 / 2.4)) - 0.055, color * 12.92, lessThanEqual(color, vec3(0.0031308)));
}

void main() {
    const vec3 light = texelFetch(bytee_textures_2d[pc.source], ivec2(gl_FragCoord.xy), 0).rgb;
    const vec3 color = tone_map(light * pc.exposure);
    out_color = vec4(pc.encode_srgb != 0 ? to_srgb(color) : color, 1.0);
}
