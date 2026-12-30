#version 460
// One triangle that covers the target, at the far end of the depth range (reverse-Z: 0).

void main() {
    const vec2 position = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2)) * 2.0 - 1.0;
    gl_Position = vec4(position, 0.0, 1.0);
}
