// Point and spot lights. The structs match src/light_grid.hpp (scalar layout); which lights reach a pixel is decided
// there.
#ifndef BYTEE_RENDER_LIGHTS_GLSL
#define BYTEE_RENDER_LIGHTS_GLSL
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_scalar_block_layout : require

const uvec2 k_light_tiles = uvec2(16, 9);
const uint k_light_slices = 128;
const float k_slices_per_doubling = 8.0;
const uint k_light_words = 32; // 32 lights each

struct Light {
    vec3 position;
    float range;
    vec3 color;
    float cone_scale;
    vec3 direction;
    float cone_offset;
    uint first_shadow_map;
    uint shadow_map_count; // 0: casts no shadows; 6: one for each direction
};

struct LightShadow { // one map: src/gpu_types.hpp
    mat4 world_to_shadow; // a perspective: w is the depth from the light
    float texel_size;     // world units, at a depth of 1
};

layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Lights { Light at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer LightShadows { LightShadow at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer LightGrid {
    uint slices[k_light_slices]; // first light (16 bits), last light
    uint tiles[k_light_tiles.x * k_light_tiles.y][k_light_words];
};

uint light_tile(vec2 pixel, vec2 picture_size) {
    const uvec2 tile = min(uvec2(pixel / picture_size * vec2(k_light_tiles)), k_light_tiles - 1);
    return tile.y * k_light_tiles.x + tile.x;
}

uint light_slice(float depth, float near_depth) {
    return uint(clamp(log2(depth / near_depth) * k_slices_per_doubling, 0.0, float(k_light_slices - 1)));
}

// Lights `first` to `last` of a word of 32, as bits.
uint light_range(uint word, uint first, uint last) {
    const uint from = max(first, word * 32) - word * 32;
    const uint to = min(last, word * 32 + 31) - word * 32;
    return bitfieldExtract(0xFFFFFFFFu, 0, int(to - from + 1)) << from;
}

// What arrives of a light at `distance` from it: a quarter at twice the distance, and nothing from its range on.
float light_left(Light light, vec3 to_light, float distance) {
    const float part = distance / light.range;
    const float window = clamp(1.0 - part * part * part * part, 0.0, 1.0);
    const float cone = clamp(-dot(to_light, light.direction) * light.cone_scale + light.cone_offset, 0.0, 1.0);
    return window * window * cone * cone / max(distance * distance, 1e-4);
}

#endif
