// Cloth that is held at u = 0. parameters[0]: how far it swings, how many waves, how fast.
void move_vertex(MeshVertex mesh, inout Vertex vertex) {
    const vec3 swing = mesh.material.parameters[0].xyz;
    const float phase = mesh.uv.x * swing.y - mesh.time * swing.z + mesh.uv.y;
    const vec3 normal = vertex.normal;
    vertex.position += normal * sin(phase) * swing.x * mesh.uv.x;
    vertex.normal -= vertex.tangent.xyz * cos(phase) * swing.x * swing.y * 0.5;
}
