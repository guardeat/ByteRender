#version 460
#extension GL_GOOGLE_include_directive : require
#include "bytee/bindless.glsl"
#include "light_format.glsl"
#include "sky.glsl"
#include "sky_draw.glsl"

layout(location = 0) in vec3 in_direction;
layout(location = 0) out vec4 out_light;

// The sun's disk, twice its real size: what one expects to see.
vec3 sun_disk(Sky sky, vec3 direction) {
    const float k_radius = 0.0093; // radians
    const float distance_to_center = length(cross(direction, sky.to_sun));
    const float inside = 1.0 - smoothstep(k_radius * 0.8, k_radius, distance_to_center);
    const bool in_front = dot(direction, sky.to_sun) > 0.0 && direction.y > 0.0;
    return in_front ? arriving_sun_light(sky) * inside * 30.0 : vec3(0.0);
}

void main() {
    const Sky sky = pc.sky.sky;
    const vec3 direction = normalize(in_direction);
    vec3 light = sky_color(sky, direction, 0.0);
    if (sky.kind == k_sky_air) {
        light += sun_disk(sky, direction);
    }
    out_light = vec4(storable(light), 1.0);
}
