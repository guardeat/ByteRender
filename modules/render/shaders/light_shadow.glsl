// How much of a point or spot light reaches a surface. Needs bytee/bindless.glsl and scene.glsl.
#include "shadow_filter.glsl"

// Which of the six maps around a light shows what lies in `direction`: src/light_shadows.cpp has the same order.
uint map_towards(vec3 direction) {
    const vec3 size = abs(direction);
    if (size.x >= size.y && size.x >= size.z) {
        return direction.x > 0.0 ? 0 : 1;
    }
    if (size.y >= size.z) {
        return direction.y > 0.0 ? 2 : 3;
    }
    return direction.z > 0.0 ? 4 : 5;
}

// For a light that casts shadows. `normal`: of the mesh; it faces the light. `to_light`: length 1.
float lamplight_at(Light light, vec3 position, vec3 normal, vec3 to_light, float distance) {
    // Step off the surface, as for the sun. Texels grow with the distance.
    const float texel = pc.view.light_shadows.at[light.first_shadow_map].texel_size * distance;
    const vec3 place = position + normal * texel * (2.0 - dot(normal, to_light));
    uint map = light.first_shadow_map;
    if (light.shadow_map_count > 1) {
        map += map_towards(place - light.position);
    }
    const vec4 shadow = pc.view.light_shadows.at[map].world_to_shadow * vec4(place, 1.0);
    return lit_part(pc.light_shadow_map, map, shadow.xyz / shadow.w);
}
