// Data every shader of the scene reads. The structs match src/gpu_types.hpp (scalar layout).
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_scalar_block_layout : require
#extension GL_EXT_shader_explicit_arithmetic_types_int64 : require

struct VertexAttributes {
    uint normal; // octahedral, 2 x 16 bits
    vec2 uv;
};

struct Instance {
    vec3 translation;
    vec4 rotation; // quaternion
    vec3 scale;
    uint material;
    uint tint; // square roots, 4 x 8 bits
};

layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Positions { vec3 at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Attributes { VertexAttributes at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Instances { Instance at[]; };

layout(buffer_reference, scalar, buffer_reference_align = 8) readonly buffer View {
    mat4 view_projection;
    Instances instances;
};

vec3 rotate(vec4 rotation, vec3 v) {
    const vec3 twice = 2.0 * cross(rotation.xyz, v);
    return v + rotation.w * twice + cross(rotation.xyz, twice);
}

vec3 to_world(Instance instance, vec3 position) {
    return instance.translation + rotate(instance.rotation, instance.scale * position);
}

// Normals take the inverse scale: they stay at right angles to a stretched surface.
vec3 normal_to_world(Instance instance, vec3 normal) {
    return normalize(rotate(instance.rotation, normal / instance.scale));
}

vec3 unpack_normal(uint packed) {
    const vec2 folded = unpackSnorm2x16(packed);
    vec3 normal = vec3(folded, 1.0 - abs(folded.x) - abs(folded.y));
    if (normal.z < 0.0) {
        normal.xy = (1.0 - abs(normal.yx)) * mix(vec2(-1.0), vec2(1.0), greaterThanEqual(normal.xy, vec2(0.0)));
    }
    return normalize(normal);
}

vec4 unpack_tint(uint packed) {
    const vec4 root = unpackUnorm4x8(packed);
    return root * root;
}
