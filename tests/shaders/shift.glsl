// Moves everything by parameters[3], and by parameters[2].x per second.
void move_vertex(MeshVertex mesh, inout Vertex vertex) {
    vertex.position += mesh.material.parameters[3].xyz;
    vertex.position.x += mesh.material.parameters[2].x * mesh.time;
}
