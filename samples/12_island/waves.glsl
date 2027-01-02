// Waves of a sea, for both functions of the surface. wave_offset_at() in main.cpp is the same: what floats follows
// it. size: height and length of the longest wave, and how fast time goes.

struct Wave {
    vec3 offset;
    vec3 normal;
};

// Rolling waves: water goes around in circles, so crests are sharper than valleys (Gerstner).
Wave waves_at(vec2 place, vec3 size, float time) {
    const vec2 directions[4] = vec2[](vec2(0.8, 0.6), vec2(-0.28, 0.96), vec2(0.96, -0.28), vec2(0.352, 0.936));
    Wave wave;
    wave.offset = vec3(0.0);
    wave.normal = vec3(0.0, 1.0, 0.0);
    float height = size.x;
    float turns = 6.2832 / size.y;
    for (int i = 0; i < 4; ++i) {
        const float phase = dot(directions[i], place) * turns - time * size.z * sqrt(9.81 * turns);
        wave.offset += height * vec3(directions[i].x * cos(phase), sin(phase), directions[i].y * cos(phase));
        wave.normal -= height * turns * vec3(directions[i].x * cos(phase), sin(phase), directions[i].y * cos(phase));
        height *= 0.5;
        turns *= 1.9;
    }
    wave.normal = normalize(wave.normal);
    return wave;
}
