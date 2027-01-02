#version 460
#extension GL_GOOGLE_include_directive : require
#include "lines.glsl"
#include "srgb.glsl"

layout(location = 0) in vec4 in_color;
layout(location = 0) out vec4 out_color;

void main() {
    out_color = vec4(pc.encode_srgb != 0 ? to_srgb(in_color.rgb) : in_color.rgb, in_color.a);
}
