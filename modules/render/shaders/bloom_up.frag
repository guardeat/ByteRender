#version 460
#extension GL_GOOGLE_include_directive : require
#include "bytee/bindless.glsl"
#include "bloom.glsl"

layout(location = 0) out vec4 out_light;

// The light of `sharp`, with a part of it replaced by the blurred light of `source`.
void main() {
    const vec2 uv = gl_FragCoord.xy * pc.pixel;
    vec3 blurred = vec3(0.0);
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            const float weight = float((2 - abs(x)) * (2 - abs(y))) / 16.0;
            blurred += weight * bytee_sample_2d_lod(pc.source, pc.bilinear, uv + vec2(x, y) * pc.texel, 0.0).rgb;
        }
    }
    const vec3 sharp = texelFetch(bytee_textures_2d[pc.sharp], ivec2(gl_FragCoord.xy), 0).rgb;
    out_light = vec4(mix(sharp, blurred, pc.amount), 1.0);
}
