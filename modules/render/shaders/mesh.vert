#version 460
#extension GL_GOOGLE_include_directive : require
#include "scene.glsl"

layout(push_constant, scalar) uniform PushConstants {
    View view;
    Positions positions;
    Attributes attributes;
} pc;

layout(location = 0) out vec3 out_normal;
layout(location = 1) flat out vec4 out_tint;

void main() {
    const Instance instance = pc.view.instances.at[gl_InstanceIndex];
    out_normal = normal_to_world(instance, unpack_normal(pc.attributes.at[gl_VertexIndex].normal));
    out_tint = unpack_tint(instance.tint);
    gl_Position = pc.view.view_projection * vec4(to_world(instance, pc.positions.at[gl_VertexIndex]), 1.0);
}
