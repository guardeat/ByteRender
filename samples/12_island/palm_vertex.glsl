// The whole tree sways, and its leaves a little faster. parameters[0]: where the wind blows to; w: how
// high the tree is.
void move_vertex(MeshVertex mesh, inout Vertex vertex) {
    const vec4 wind = mesh.material.parameters[0];
    const float phase = dot(mesh.object_position.xz, vec2(0.7, 1.3));
    const float up = mesh.position.y / wind.w;
    const float sway = (0.6 + 0.4 * sin(mesh.time * 0.9 + phase)) * up * up;
    const float out_there = length(mesh.position.xz - vec2(1.0, 0.0)) * step(0.75, up); // of the leaves, from the trunk
    const float flutter = sin(mesh.time * 2.6 + phase + mesh.position.x * 1.7 + mesh.position.z * 2.3) * out_there;
    vertex.position += wind.xyz * sway + vec3(0.0, 0.05, 0.0) * flutter;
}
