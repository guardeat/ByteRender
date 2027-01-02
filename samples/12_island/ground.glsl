#include "land.glsl"
#include "noise.glsl"

// Sand, darker where the sea wets it, and soil where grass grows. base_color: the sand; parameters[0]: the soil's
// color, and from which height on there is grass.
void make_surface(SurfacePoint point, inout Surface surface) {
    const vec2 place = point.position.xz;
    const float patches = noise_at(place * 0.35).x;
    const float grains = noise_at(place * 23.0).x * 0.6 + noise_at(place * 61.0).x * 0.4;
    const vec4 soil = point.material.parameters[0];
    const vec3 sand = surface.base_color * (0.8 + 0.2 * patches + 0.16 * (grains - 0.5));
    const float wet = 1.0 - smoothstep(0.1, 0.5, point.position.y + 0.25 * (patches - 0.5));
    const float grown = smoothstep(-0.25, 0.35, point.position.y - soil.w + (patches - 0.5) * 0.5);
    surface.base_color = mix(sand * mix(1.0, 0.5, wet), soil.rgb * (0.7 + 0.6 * patches), grown);
    surface.roughness = mix(1.0, 0.45, wet);
}
