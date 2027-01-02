#version 460
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_scalar_block_layout : require
#include "bytee/bindless.glsl"

layout(push_constant, scalar) uniform PushConstants {
    vec3 position; // the camera's
    vec3 forward;  // render::CameraRays
    vec3 right;
    vec3 up;
    vec3 color; // of the fog
    float density; // per world unit, at height 0
    float falloff; // how fast it gets thinner with height
    uint light;
    uint distance;
} pc;

layout(location = 0) out vec4 out_light;

void main() {
    const ivec2 pixel = ivec2(gl_FragCoord.xy);
    const vec3 light = texelFetch(bytee_textures_2d[pc.light], pixel, 0).rgb;
    const float along = texelFetch(bytee_textures_2d[pc.distance], pixel, 0).r;

    const vec2 place = gl_FragCoord.xy / vec2(textureSize(bytee_textures_2d[pc.light], 0)) * 2.0 - 1.0;
    const vec3 ray = (pc.forward + place.x * pc.right - place.y * pc.up) * min(along, 1000.0);
    // All the fog between the camera and there, whose density is density * exp(-falloff * height).
    const float fall = pc.falloff * ray.y;
    const float mean = abs(fall) > 1e-3 ? (1.0 - exp(-fall)) / fall : 1.0;
    const float fog = pc.density * exp(-pc.falloff * pc.position.y) * mean * length(ray);
    out_light = vec4(mix(pc.color, light, exp(-fog)), 1.0);
}
