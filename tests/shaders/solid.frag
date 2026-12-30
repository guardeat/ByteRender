#version 460
#extension GL_EXT_scalar_block_layout : require
layout(push_constant, scalar) uniform PushConstants {
    vec3 color; // linear
} pc;

layout(location = 0) out vec4 out_color;

void main() {
    out_color = vec4(pc.color, 1.0);
}
