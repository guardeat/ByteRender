#ifndef ISLAND_NOISE_GLSL
#define ISLAND_NOISE_GLSL

float random_at(vec2 cell) {
    vec3 p = fract(vec3(cell.xyx) * 0.1031);
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}

// From 0 to 1, smooth, a new value every unit. yz: how it changes along x and y.
vec3 noise_at(vec2 place) {
    const vec2 cell = floor(place);
    const vec2 f = place - cell;
    const vec2 blend = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    const vec2 slope = 30.0 * f * f * (f * (f - 2.0) + 1.0);
    const float a = random_at(cell);
    const float b = random_at(cell + vec2(1.0, 0.0));
    const float c = random_at(cell + vec2(0.0, 1.0));
    const float d = random_at(cell + vec2(1.0, 1.0));
    const float k = a - b - c + d;
    return vec3(a + (b - a) * blend.x + (c - a) * blend.y + k * blend.x * blend.y,
                slope * (vec2(b - a, c - a) + k * blend.yx));
}

#endif
