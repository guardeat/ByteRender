// Gusts run over the field; roots stay where they are. parameters[0]: where the wind blows to, and how fast.
void move_vertex(MeshVertex mesh, inout Vertex vertex) {
    const vec4 wind = mesh.material.parameters[0];
    const float gust = 0.6 + 0.4 * sin(dot(mesh.object_position.xz, wind.xz) * 3.0 - mesh.time * wind.w) +
                       0.2 * sin(mesh.object_position.x * 17.0 + mesh.time * 5.0);
    const float height = vertex.position.y - mesh.object_position.y; // of tufts that stand upright
    const float bend = height * mesh.position.y; // the more the higher, and small tufts less
    vertex.position += vec3(wind.x, -0.3, wind.z) * gust * bend;
    vertex.normal = vec3(0.0, 1.0, 0.0); // lit like the ground it grows on
}
