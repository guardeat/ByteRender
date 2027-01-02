// Directions in 32 bits, as src/gpu_types.cpp packs them: the sphere folded onto a square. In tangents the lowest bit
// of the upper half is set if the bitangent is turned around.

// The lower half of the sphere goes to the corners of the square, and back.
vec2 fold(vec2 xy) {
    return (1.0 - abs(xy.yx)) * mix(vec2(-1.0), vec2(1.0), greaterThanEqual(xy, vec2(0.0)));
}

vec3 unpack_direction(uint packed) {
    const vec2 folded = unpackSnorm2x16(packed);
    vec3 direction = vec3(folded, 1.0 - abs(folded.x) - abs(folded.y));
    if (direction.z < 0.0) {
        direction.xy = fold(direction.xy);
    }
    return normalize(direction);
}

uint pack_direction(vec3 direction) {
    direction /= abs(direction.x) + abs(direction.y) + abs(direction.z);
    if (direction.z < 0.0) {
        direction.xy = fold(direction.xy);
    }
    return packSnorm2x16(direction.xy);
}

float unpack_bitangent_sign(uint packed_tangent) {
    return (packed_tangent & 0x10000u) != 0 ? -1.0 : 1.0;
}

uint pack_tangent(vec3 tangent, float bitangent_sign) {
    const uint packed = pack_direction(tangent) & ~0x10000u;
    return bitangent_sign < 0.0 ? packed | 0x10000u : packed;
}

vec4 unpack_tint(uint packed) {
    const vec4 root = unpackUnorm4x8(packed);
    return root * root;
}
