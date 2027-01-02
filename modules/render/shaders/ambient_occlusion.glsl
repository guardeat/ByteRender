// What both steps of ambient occlusion know: src/ambient_occlusion.cpp. The first works on every second pixel of every
// second row.
#include "bytee/bindless.glsl"

layout(push_constant) uniform PushConstants {
    vec2 picture_size; // pixels
    vec2 view_size;    // half of what is seen at a distance of 1: to the side and up
    float radius;      // world units
    float strength;
    uint light;
    uint distance;
    uint visibility;
} pc;

float distance_at(ivec2 pixel) {
    return texelFetch(bytee_textures_2d[pc.distance], clamp(pixel, ivec2(0), ivec2(pc.picture_size) - 1), 0).r;
}

// How 1 / distance changes from pixel to pixel: on a flat surface everywhere the same. Of the two neighbors in each
// direction, the one that lies nearer is asked: the other may belong to something else.
vec2 slope_at(ivec2 pixel, float distance) {
    const float here = 1.0 / distance;
    const float left = here - 1.0 / distance_at(pixel - ivec2(1, 0));
    const float right = 1.0 / distance_at(pixel + ivec2(1, 0)) - here;
    const float above = here - 1.0 / distance_at(pixel - ivec2(0, 1));
    const float below = 1.0 / distance_at(pixel + ivec2(0, 1)) - here;
    vec2 slope = vec2(abs(left) < abs(right) ? left : right, abs(above) < abs(below) ? above : below);
    if (pixel.x == 0 || pixel.x == int(pc.picture_size.x) - 1) { // the pixel beyond the edge is the edge itself
        slope.x = pixel.x == 0 ? right : left;
    }
    if (pixel.y == 0 || pixel.y == int(pc.picture_size.y) - 1) {
        slope.y = pixel.y == 0 ? below : above;
    }
    return slope;
}
