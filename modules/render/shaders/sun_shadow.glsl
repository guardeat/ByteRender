// How much of the sun reaches a surface. Needs bytee/bindless.glsl and scene.glsl.

// Through one cascade: a 3x3 tent of filtered comparisons, about two texels to each side.
float light_through(Cascade cascade, uint layer, vec3 position, vec3 normal) {
    const vec3 to_sun = pc.view.sky.sky.to_sun;
    // Step off the surface, more at grazing angles, so it does not shadow itself.
    const float n_dot_l = dot(normal, to_sun);
    const vec3 shadow =
        (cascade.world_to_shadow * vec4(position + normal * cascade.texel_size * (2.0 - n_dot_l), 1.0)).xyz;
    const vec2 uv = vec2(shadow.x * 0.5 + 0.5, 0.5 - shadow.y * 0.5); // clip space is Y-up, uv is Y-down
    const vec2 texel = 1.0 / vec2(textureSize(bytee_textures_2d_array[pc.shadow_map], 0).xy);
    float light = 0.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            const float weight = float((2 - abs(x)) * (2 - abs(y))) / 16.0;
            light += weight * bytee_sample_2d_array_shadow(pc.shadow_map, pc.view.shadow_sampler,
                                                           uv + vec2(x, y) * texel, layer, shadow.z);
        }
    }
    return light;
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
