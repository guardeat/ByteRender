#version 460
#extension GL_GOOGLE_include_directive : require
#include "bytee/bindless.glsl"
#include "bloom.glsl"

layout(location = 0) out vec4 out_light;

vec3 light_at(vec2 uv, vec2 offset) {
    return bytee_sample_2d_lod(pc.source, pc.bilinear, uv + offset * pc.texel, 0.0).rgb;
}

// Half as large. Five overlapping squares of 2 x 2 texels: small things do not flicker when they move. After Jimenez,
// "Next Generation Post Processing in Call of Duty: Advanced Warfare".
void main() {
    const vec2 uv = gl_FragCoord.xy * pc.pixel;
    vec3 corners[9];
    for (int i = 0; i < 9; ++i) {
        corners[i] = light_at(uv, vec2(i % 3 - 1, i / 3 - 1) * 2.0);
    }
    vec3 squares[5];
    squares[0] = (corners[0] + corners[1] + corners[3] + corners[4]) * 0.25;
    squares[1] = (corners[1] + corners[2] + corners[4] + corners[5]) * 0.25;
    squares[2] = (corners[3] + corners[4] + corners[6] + corners[7]) * 0.25;
    squares[3] = (corners[4] + corners[5] + corners[7] + corners[8]) * 0.25;
    squares[4] = (light_at(uv, vec2(-1.0, -1.0)) + light_at(uv, vec2(1.0, -1.0)) + light_at(uv, vec2(-1.0, 1.0)) +
                  light_at(uv, vec2(1.0, 1.0))) * 0.25;

    vec3 sum = vec3(0.0);
    float weights = 0.0;
    for (int i = 0; i < 5; ++i) {
        // At first, single very bright pixels count less: they would flash as large blots.
        const float peak = max(squares[i].r, max(squares[i].g, squares[i].b));
        const float weight = (i == 4 ? 0.5 : 0.125) * (pc.calms != 0 ? 1.0 / (1.0 + peak) : 1.0);
        sum += squares[i] * weight;
        weights += weight;
    }
    out_light = vec4(sum / weights, 1.0);
}
