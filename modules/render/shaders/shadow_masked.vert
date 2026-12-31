#version 460
#extension GL_GOOGLE_include_directive : require
#include "packing.glsl"
#include "scene.glsl"

#include "instance.glsl"

layout(location = 0) out vec2 out_uv;
layout(location = 1) flat out float out_opacity;
layout(location = 2) flat out uint out_material;

// Meshes with holes as the sun sees them.
void main() {
    const Instance instance = visible_instance(gl_InstanceIndex);
    out_uv = pc.attributes.at[gl_VertexIndex].uv;
    out_opacity = unpack_tint(instance.tint).a;
    out_material = instance.material;
    gl_Position = pc.view.view_projection * vec4(to_world(instance, pc.positions.at[gl_VertexIndex]), 1.0);
}
