// Vertices as they lie in memory. The structs match src/gpu_types.hpp (scalar layout).
#ifndef BYTEE_RENDER_VERTEX_TYPES_GLSL
#define BYTEE_RENDER_VERTEX_TYPES_GLSL

#extension GL_EXT_buffer_reference : require
#extension GL_EXT_scalar_block_layout : require
#extension GL_EXT_shader_explicit_arithmetic_types_int64 : require

struct VertexAttributes {
    uint normal;  // packing.glsl
    uint tangent;
    vec2 uv;
};

layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Positions { vec3 at[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Attributes { VertexAttributes at[]; };

#endif
