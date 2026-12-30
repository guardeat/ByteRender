#version 460

layout(location = 0) in vec3 in_normal;
layout(location = 1) flat in vec4 in_tint;
layout(location = 0) out vec4 out_color;

void main() {
    out_color = vec4(in_tint.rgb, 1.0);
}
