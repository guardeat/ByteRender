#include "waves.glsl"

void move_vertex(MeshVertex mesh, inout Vertex vertex) {
    const Wave wave = waves_at(vertex.position.xz, mesh.material.parameters[0].xyz, mesh.time);
    vertex.position += wave.offset;
    vertex.normal = wave.normal;
}
