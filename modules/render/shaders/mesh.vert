#version 460
#extension GL_GOOGLE_include_directive : require
#include "packing.glsl"
#include "scene.glsl"

#include "instance.glsl"

layout(location = 0) out vec3 out_position;
layout(location = 1) out vec3 out_normal;
layout(location = 2) out vec4 out_tangent;
layout(location = 3) out vec2 out_uv;
layout(location = 4) flat out vec4 out_tint;
layout(location = 5) flat out uint out_material;
layout(location = 6) flat out float out_mirrored;

void main() {
    const Instance instance = visible_instance(gl_InstanceIndex);
    const VertexAttributes attributes = pc.attributes.at[gl_VertexIndex];
    // A mirrored instance turns its tangent space inside out.
    const float mirrored = sign(instance.scale.x * instance.scale.y * instance.scale.z);

    out_position = to_world(instance, pc.positions.at[gl_VertexIndex]);
    out_normal = normalize(normal_to_world(instance, unpack_direction(attributes.normal)));
    out_tangent = vec4(direction_to_world(instance, unpack_direction(attributes.tangent)),
                       unpack_bitangent_sign(attributes.tangent) * mirrored);
    out_uv = attributes.uv;
    out_tint = unpack_tint(instance.tint);
    out_material = instance.material;
    out_mirrored = mirrored;
    gl_Position = pc.view.view_projection * vec4(out_position, 1.0);
}
