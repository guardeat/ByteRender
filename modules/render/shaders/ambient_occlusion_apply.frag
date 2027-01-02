#version 460
#extension GL_GOOGLE_include_directive : require
#include "ambient_occlusion.glsl"

layout(location = 0) out vec4 out_light;

// Brings together what the pixels around found out, each from other directions, if they lie on the same surface.
float visibility_at(ivec2 pixel, float distance) {
    const float k_strictness = 30.0; // at 1 / 30 of the distance off the surface, a pixel does not count at all
    const float here = 1.0 / distance;
    const vec2 slope = slope_at(pixel, distance);
    const ivec2 size = textureSize(bytee_textures_2d[pc.visibility], 0);
    const ivec2 first = (pixel - 3) >> 1; // of 4 x 4: one of each kind
    float sum = 0.0;
    float weights = 0.0;
    for (int y = 0; y < 4; ++y) {
        for (int x = 0; x < 4; ++x) {
            const ivec2 texel = clamp(first + ivec2(x, y), ivec2(0), size - 1);
            const ivec2 place = texel * 2;
            const float expected = here + dot(slope, vec2(place - pixel));
            const float off = abs(1.0 / distance_at(place) - expected) * distance;
            const float weight = max(1.0 - off * k_strictness, 1e-4);
            sum += weight * texelFetch(bytee_textures_2d[pc.visibility], texel, 0).r;
            weights += weight;
        }
    }
    return sum / weights;
}

void main() {
    const ivec2 pixel = ivec2(gl_FragCoord.xy);
    const vec4 light = texelFetch(bytee_textures_2d[pc.light], pixel, 0);
    const float from_around = 1.0 - light.a; // the part of the light that can be blocked: mesh_main.glsl
    float left = 1.0;
    if (from_around > 0.0) {
        left -= pc.strength * from_around * (1.0 - visibility_at(pixel, distance_at(pixel)));
    }
    out_light = vec4(light.rgb * left, 1.0);
}
