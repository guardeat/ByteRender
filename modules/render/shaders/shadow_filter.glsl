// How much of the light a shadow map lets through to a place. Needs bytee/bindless.glsl and scene.glsl.
#ifndef BYTEE_RENDER_SHADOW_FILTER_GLSL
#define BYTEE_RENDER_SHADOW_FILTER_GLSL

// A 3x3 tent of filtered comparisons, about two texels to each side. `place`: in the clip space of the map.
float lit_part(uint map, uint layer, vec3 place) {
    const vec2 uv = vec2(place.x * 0.5 + 0.5, 0.5 - place.y * 0.5); // clip space is Y-up, uv is Y-down
    const vec2 texel = 1.0 / vec2(textureSize(bytee_textures_2d_array[map], 0).xy);
    float light = 0.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            const float weight = float((2 - abs(x)) * (2 - abs(y))) / 16.0;
            light += weight * bytee_sample_2d_array_shadow(map, pc.view.shadow_sampler, uv + vec2(x, y) * texel, layer,
                                                           place.z);
        }
    }
    return light;
}

#endif
