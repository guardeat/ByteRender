// From packed vertices and instances to the world.

vec3 rotate(vec4 rotation, vec3 v) {
    const vec3 twice = 2.0 * cross(rotation.xyz, v);
    return v + rotation.w * twice + cross(rotation.xyz, twice);
}

vec3 to_world(Instance instance, vec3 position) {
    return instance.translation + rotate(instance.rotation, instance.scale * position);
}

vec3 direction_to_world(Instance instance, vec3 direction) {
    return rotate(instance.rotation, instance.scale * direction);
}

// Normals take the inverse scale: they stay at right angles to a stretched surface.
vec3 normal_to_world(Instance instance, vec3 normal) {
    return rotate(instance.rotation, normal / instance.scale);
}

vec3 unpack_direction(uint packed) {
    const vec2 folded = unpackSnorm2x16(packed);
    vec3 direction = vec3(folded, 1.0 - abs(folded.x) - abs(folded.y));
    if (direction.z < 0.0) {
        direction.xy = (1.0 - abs(direction.yx)) * mix(vec2(-1.0), vec2(1.0), greaterThanEqual(direction.xy, vec2(0.0)));
    }
    return normalize(direction);
}

float unpack_bitangent_sign(uint packed_tangent) {
    return (packed_tangent & 0x10000u) != 0 ? -1.0 : 1.0;
}

vec4 unpack_tint(uint packed) {
    const vec4 root = unpackUnorm4x8(packed);
    return root * root;
}
