// The vertex shader of meshes. MOVES_VERTICES is defined if there is a move_vertex() (surface_vertex.glsl), and
// ONLY_POSITION for shadows of surfaces without holes.
#include "packing.glsl"
#include "surface_vertex.glsl"

#include "instance.glsl"

#ifndef ONLY_POSITION
layout(location = 0) out vec3 out_position;
layout(location = 1) out vec3 out_normal;
layout(location = 2) out vec4 out_tangent;
layout(location = 3) out vec2 out_uv;
layout(location = 4) flat out vec4 out_tint;
layout(location = 5) flat out uint out_material;
layout(location = 6) flat out float out_mirrored;
#endif

// -1: a mirrored instance, which turns its tangent space inside out.
float mirrored_sign(Instance instance) {
    return sign(instance.scale.x * instance.scale.y * instance.scale.z);
}

Vertex placed_vertex(Instance instance, vec3 position, VertexAttributes attributes) {
    Vertex vertex;
    vertex.position = to_world(instance, position);
    vertex.normal = normalize(normal_to_world(instance, unpack_direction(attributes.normal)));
    vertex.tangent = vec4(direction_to_world(instance, unpack_direction(attributes.tangent)),
                          unpack_bitangent_sign(attributes.tangent) * mirrored_sign(instance));
    return vertex;
}

#ifdef MOVES_VERTICES
void move(Instance instance, vec3 position, VertexAttributes attributes, inout Vertex vertex) {
    MeshVertex mesh;
    mesh.position = position;
    mesh.uv = attributes.uv;
    mesh.object_position = instance.translation;
    mesh.tint = unpack_tint(instance.tint);
    mesh.time = pc.view.time;
    mesh.material = pc.view.materials.at[instance.material];

    const vec3 from = vertex.position;
    move_vertex(mesh, vertex);
    // What is culled relies on it.
    const vec3 offset = vertex.position - from;
    vertex.position = from + offset * min(1.0, mesh.material.max_offset / max(length(offset), 1e-9));
    vertex.normal = normalize(vertex.normal);
}
#endif

void main() {
    const Instance instance = visible_instance(gl_InstanceIndex);
    const vec3 position = pc.positions.at[gl_VertexIndex];
    const VertexAttributes attributes = pc.attributes.at[gl_VertexIndex];
    Vertex vertex = placed_vertex(instance, position, attributes);
#ifdef MOVES_VERTICES
    move(instance, position, attributes, vertex);
#endif
#ifndef ONLY_POSITION
    out_position = vertex.position;
    out_normal = vertex.normal;
    out_tangent = vertex.tangent;
    out_uv = attributes.uv;
    out_tint = unpack_tint(instance.tint);
    out_material = instance.material;
    out_mirrored = mirrored_sign(instance);
#endif
    gl_Position = pc.view.view_projection * vec4(vertex.position, 1.0);
}
