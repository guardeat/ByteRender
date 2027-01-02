#include "waves.glsl"

// The mesh gets coarser away from its middle, where the camera is: short waves would be jagged there.
void move_vertex(MeshVertex mesh, inout Vertex vertex) {
    const float cell = 0.012 * distance(vertex.position.xz, mesh.object_position.xz);
    vertex.position += waves_at(vertex.position.xz, mesh.material.parameters[0].xyz, mesh.time, cell * 3.0).offset;
}
