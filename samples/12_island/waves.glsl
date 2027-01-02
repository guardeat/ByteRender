// Waves of the sea, for both functions of its surface. wave_offset_at() in sea.cpp is the same: what floats follows it.
#include "land.glsl"

const int k_wave_count = 5;

struct Wave {
    vec3 offset;
    vec3 normal;
};

// What is left of the waves: they get lower where the water is shallow.
float wave_strength_at(vec2 place) {
    return mix(0.12, 1.0, smoothstep(-0.3, 4.0, -land_height_at(place)));
}

// Rolling waves: water goes around in circles, so crests are sharper than valleys (Gerstner). size: height and length
// of the longest wave, and how fast time goes. Waves shorter than `shortest` are left out.
Wave waves_at(vec2 rest, vec3 size, float time, float shortest) {
    const vec2 directions[k_wave_count] = vec2[](vec2(0.8, 0.6), vec2(0.515, 0.857), vec2(0.985, 0.174),
                                                 vec2(0.26, 0.966), vec2(0.94, -0.342));
    Wave wave;
    wave.offset = vec3(0.0);
    wave.normal = vec3(0.0, 1.0, 0.0);
    float height = size.x * wave_strength_at(rest);
    float turns = 6.2832 / size.y;
    for (int i = 0; i < k_wave_count; ++i) {
        const float left = height * smoothstep(1.0, 2.0, 6.2832 / (turns * max(shortest, 1e-4)));
        const float phase = dot(directions[i], rest) * turns - time * size.z * sqrt(9.81 * turns);
        const vec3 circle = vec3(directions[i].x * cos(phase), sin(phase), directions[i].y * cos(phase));
        wave.offset += left * circle;
        wave.normal -= left * turns * circle;
        height *= 0.58;
        turns *= 1.63;
    }
    wave.normal = normalize(wave.normal);
    return wave;
}
