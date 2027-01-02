#version 460
#extension GL_GOOGLE_include_directive : require
#include "fullscreen.glsl"
#include "sky_draw.glsl"

layout(location = 0) out vec3 out_direction;

// Behind everything (reverse-Z: 0).
void main() {
    const vec2 position = fullscreen_corner(gl_VertexIndex);
    out_direction = pc.forward + pc.right * position.x + pc.up * position.y;
    gl_Position = vec4(position, 0.0, 1.0);
}
