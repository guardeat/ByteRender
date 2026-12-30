#version 460
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_scalar_block_layout : require
#extension GL_GOOGLE_include_directive : require
#include "srgb.glsl"

layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer LineVertices { float at[]; };
layout(push_constant, scalar) uniform PushConstants {
    mat4 view_projection;
    LineVertices vertices;
    uint encode_srgb; // the target's format does not do it
} pc;

layout(location = 0) in vec4 in_color;
layout(location = 0) out vec4 out_color;

void main() {
    out_color = vec4(pc.encode_srgb != 0 ? to_srgb(in_color.rgb) : in_color.rgb, in_color.a);
}
