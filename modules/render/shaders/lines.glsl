#extension GL_EXT_buffer_reference : require
#extension GL_EXT_scalar_block_layout : require

struct LineVertex {
    vec3 position;
    vec4 color;
};
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer LineVertices { LineVertex at[]; };

layout(push_constant, scalar) uniform PushConstants { // src/line_pass.cpp
    mat4 view_projection;
    LineVertices vertices;
    uint encode_srgb; // the target's format does not do it
} pc;
