// How much of the sun reaches a surface. Needs bytee/bindless.glsl and scene.glsl.
#include "shadow_filter.glsl"

// Through one cascade.
float light_through(Cascade cascade, uint layer, vec3 position, vec3 normal) {
    const vec3 to_sun = pc.view.sky.sky.to_sun;
    // Step off the surface, more at grazing angles, so it does not shadow itself.
    const float n_dot_l = dot(normal, to_sun);
    const vec3 shadow =
        (cascade.world_to_shadow * vec4(position + normal * cascade.texel_size * (2.0 - n_dot_l), 1.0)).xyz;
    return lit_part(pc.shadow_map, layer, shadow);
}

// `normal`: of the mesh, not of a normal map; it faces the sun. `depth`: along the view direction. From the last
// cascade on there are no shadows.
float sunlight_at(vec3 position, vec3 normal, float depth) {
    uint layer = 0;
    while (layer < pc.view.cascade_count && depth >= pc.view.cascades.at[layer].end) {
        ++layer;
    }
    if (layer == pc.view.cascade_count) {
        return 1.0;
    }
    const Cascade cascade = pc.view.cascades.at[layer];
    const float light = light_through(cascade, layer, position, normal);
    if (depth <= cascade.blend_start) {
        return light;
    }
    const uint next = layer + 1;
    const float next_light =
        next < pc.view.cascade_count ? light_through(pc.view.cascades.at[next], next, position, normal) : 1.0;
    return mix(light, next_light, (depth - cascade.blend_start) / (cascade.end - cascade.blend_start));
}
