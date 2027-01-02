#version 460
#extension GL_GOOGLE_include_directive : require
#include "ambient_occlusion.glsl"

// How much of the light from around reaches a place, from 0 to 1. In slices through the line of sight, it is looked for
// how high the surroundings stand on both sides; how much of the light comes through between them is known exactly then
// (Jimenez et al., Practical Realtime Strategies for Accurate Indirect Occlusion, 2016).
//
// Places are as the camera sees them: x to the right, y down, z away from it.

layout(location = 0) out float out_visibility;

const int k_slices = 2;
const int k_steps = 4; // on each side
const float k_half_pi = 1.5707963;
const float k_pi = 3.1415927;
const float k_largest_part = 0.4; // of the picture's height: what is very near would read all over the picture

vec3 place_at(vec2 pixel, float distance) {
    return vec3((pixel / pc.picture_size * 2.0 - 1.0) * pc.view_size, 1.0) * distance;
}

// 1 / distance = a * x + b * y + c on a plane, and (a, b, c) in these units points along its normal.
vec3 normal_at(vec2 pixel, float distance, vec2 slope, vec3 to_camera) {
    const vec2 per_unit = slope * pc.picture_size * 0.5 / pc.view_size;
    const vec2 place = (pixel / pc.picture_size * 2.0 - 1.0) * pc.view_size;
    const vec3 normal = normalize(vec3(per_unit, 1.0 / distance - dot(per_unit, place)));
    return dot(normal, to_camera) < 0.0 ? -normal : normal;
}

// Different for each of 4 x 4 pixels, which the next step brings together: 0 to 1.
float pattern(ivec2 pixel) {
    const int k_order[16] = int[](0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5);
    return (float(k_order[(pixel.y & 3) * 4 + (pixel.x & 3)]) + 0.5) / 16.0;
}

float light_between(float horizon, float normal_angle) {
    return cos(normal_angle) + 2.0 * horizon * sin(normal_angle) - cos(2.0 * horizon - normal_angle);
}

void main() {
    const ivec2 pixel = ivec2(gl_FragCoord.xy) * 2;
    const float distance = distance_at(pixel);
    const float pixels_per_unit = pc.picture_size.y * 0.5 / (pc.view_size.y * distance);
    const float reach = min(pc.radius * pixels_per_unit, pc.picture_size.y * k_largest_part); // pixels
    if (reach < 1.0) { // also where nothing is
        out_visibility = 1.0;
        return;
    }
    const float radius = reach / pixels_per_unit;
    const vec2 middle = vec2(pixel) + 0.5;
    const vec3 place = place_at(middle, distance);
    const vec3 to_camera = -normalize(place);
    const vec2 slope = slope_at(pixel, distance);
    const vec3 normal = normal_at(middle, distance, slope, to_camera);

    const float turn = pattern(pixel / 2);
    const float offset = pattern((pixel / 2).yx + ivec2(1, 2));
    float open = 0.0; // as it would be with nothing around
    float seen = 0.0;
    for (int slice = 0; slice < k_slices; ++slice) {
        const float angle = (float(slice) + turn) * k_pi / float(k_slices);
        const vec2 direction = vec2(cos(angle), sin(angle));
        const vec3 along = vec3(direction, 0.0);
        const vec3 across = along - dot(along, to_camera) * to_camera;
        const vec3 axis = normalize(cross(along, to_camera));
        const vec3 in_slice = normal - axis * dot(normal, axis);
        const float size = max(length(in_slice), 1e-4);
        const float normal_angle =
            sign(dot(across, in_slice)) * acos(clamp(dot(in_slice, to_camera) / size, -1.0, 1.0));

        // Cosines of how high the surroundings stand; at first, the surface itself.
        const vec2 lowest = vec2(cos(normal_angle - k_half_pi), cos(normal_angle + k_half_pi));
        vec2 horizons = lowest;
        for (int i = 0; i < k_steps; ++i) {
            const float part = (float(i) + offset) / float(k_steps);
            const vec2 shift = direction * max(part * part * reach, 1.0 + float(i)); // denser near the place
            for (int side = 0; side < 2; ++side) {
                const vec2 exactly = middle + (side == 0 ? -shift : shift);
                const ivec2 there = ivec2(floor(exactly));
                if (any(lessThan(there, ivec2(0))) || any(greaterThanEqual(there, ivec2(pc.picture_size)))) {
                    continue;
                }
                // The middle of the pixel lies beside the slice. Without taking that into account, a flat surface seen at
                // a slant would seem to stand in its own way.
                const float closeness = 1.0 / distance_at(there) + dot(slope, exactly - vec2(there) - 0.5);
                const vec3 to_there = place_at(exactly, 1.0 / max(closeness, 1e-10)) - place;
                const float far = length(to_there);
                // What is farther away counts less and less, up to the radius.
                const float counts = clamp(2.0 - 2.0 * far / radius, 0.0, 1.0);
                const float height = mix(lowest[side], dot(to_there, to_camera) / max(far, 1e-6), counts);
                horizons[side] = max(horizons[side], height);
            }
        }
        const vec2 angles = vec2(-acos(clamp(horizons.x, -1.0, 1.0)), acos(clamp(horizons.y, -1.0, 1.0)));
        const vec2 widest = vec2(normal_angle - k_half_pi, normal_angle + k_half_pi);
        seen += size * (light_between(angles.x, normal_angle) + light_between(angles.y, normal_angle));
        open += size * (light_between(widest.x, normal_angle) + light_between(widest.y, normal_angle));
    }
    out_visibility = clamp(seen / max(open, 1e-4), 0.0, 1.0);
}
