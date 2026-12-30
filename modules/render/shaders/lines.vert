#version 460
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_scalar_block_layout : require

struct LineVertex {
    vec3 position;
    vec4 color;
};
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer LineVertices { LineVertex at[]; };

layout(push_constant, scalar) uniform PushConstants {
    mat4 view_projection;
    LineVertices vertices;
    uint encode_srgb;
} pc;

layout(location = 0) out vec4 out_color;

void main() {
    const LineVertex vertex = pc.vertices.at[gl_VertexIndex];
    out_color = vertex.color;
    gl_Position = pc.view_projection * vec4(vertex.position, 1.0);
}
