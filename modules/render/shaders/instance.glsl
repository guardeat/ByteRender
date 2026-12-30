// From a mesh to the world.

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
