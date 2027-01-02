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

// -1: a mirrored instance, which turns its tangent space inside out.
float mirrored_sign(Instance instance) {
    return instance.scale.x * instance.scale.y * instance.scale.z < 0.0 ? -1.0 : 1.0;
}

// Normals take the inverse scale: they stay at right angles to a stretched surface. Times the product of all three, so
// that nothing is divided by 0: flat objects have normals, too. Zero where such an object is seen edge-on.
vec3 normal_to_world(Instance instance, vec3 normal) {
    const vec3 inverse_scale = instance.scale.yzx * instance.scale.zxy * mirrored_sign(instance);
    const vec3 turned = rotate(instance.rotation, normal * inverse_scale);
    return turned / max(length(turned), 1e-20);
}
