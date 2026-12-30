#version 460
#extension GL_GOOGLE_include_directive : require
#include "sky_draw.glsl"

layout(location = 0) out vec3 out_direction;

// One triangle that covers the picture, behind everything (reverse-Z: 0).
void main() {
    const vec2 position = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2)) * 2.0 - 1.0;
    out_direction = pc.forward + pc.right * position.x + pc.up * position.y;
    gl_Position = vec4(position, 0.0, 1.0);
}
