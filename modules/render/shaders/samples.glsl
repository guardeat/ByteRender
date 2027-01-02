// Sample `index` of a pixel, of a texture that has `count` samples per pixel: 1 or more.
vec4 load_sample(uint texture_index, ivec2 pixel, int index, int count) {
    return count == 1 ? texelFetch(bytee_textures_2d[texture_index], pixel, 0)
                      : bytee_load_2d_ms(texture_index, pixel, index);
}
