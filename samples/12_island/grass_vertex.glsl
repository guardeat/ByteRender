// Two things move grass: wind, and the distance to the camera. Farther away, fewer, wider and simpler tufts do; before
// those take over (grass.cpp), some tufts shrink into the ground while the rest take the shape of those that follow. So
// nobody sees the change.
//
// parameters[0]: where the wind blows to, and how fast; [1]: the camera's position, and half the width of a blade;
// [2]: from which distance to which the tufts change, and how much wider (half of it) and farther apart their blades
// become; [3].x: into how many straight parts. tint.a: 1 if the tuft stays, else 0. uv.x: twice the blade's number, and
// from 0 to 1 across it.

const float k_blades = 6.0;
const float k_lean = 0.45;

// The square of `height` along a blade of so many straight parts: how far it leans out, and how much narrower it is.
float bent_in_parts(float height, float parts) {
    const float low = min(floor(height * parts), parts - 1.0) / parts;
    const float high = low + 1.0 / parts;
    return mix(low * low, high * high, (height - low) * parts);
}

// `bent`: as above, of the blade as it is now.
void change_with_distance(MeshVertex mesh, float changed, float size, float bent, inout Vertex vertex) {
    const vec4 change = mesh.material.parameters[2];
    const float blade = floor(mesh.uv.x * 0.5);
    const float side = (mesh.uv.x - blade * 2.0) * 2.0 - 1.0;
    const float height = 1.0 - mesh.uv.y;
    const float blade_length = height > 0.0 ? mesh.position.y / height : 0.0;
    const vec2 outwards = normalize(vertex.normal.xz);
    const vec2 across = vec2(outwards.y, -outwards.x) * side;
    const float width = change.z + mesh.material.parameters[1].w; // half of it, at the end of the change
    const float now = mix(mesh.material.parameters[1].w, width, changed) * (1.0 - bent);
    const float was = mesh.material.parameters[1].w * (1.0 - height * height);
    const float apart = sqrt((blade + 0.5) / k_blades) * change.w * changed;
    const float lean = k_lean * (bent - height * height) * blade_length;
    vertex.position.xz += (across * (now - was) + outwards * (apart + lean)) * size;
}

// How far gusts bend a tuft; they run over the field.
float gust_at(vec2 root, vec4 wind, float time) {
    const float along = dot(root, normalize(wind.xz));
    const float across = dot(root, normalize(vec2(-wind.z, wind.x)));
    return 0.55 + 0.3 * sin(along * 0.55 - time * wind.w + sin(across * 0.3) * 1.5) +
           0.15 * sin(along * 1.7 - time * wind.w * 1.9 + across * 0.6) +
           0.12 * sin(root.x * 17.0 + root.y * 29.0 + time * 4.0);
}

void move_vertex(MeshVertex mesh, inout Vertex vertex) {
    const vec4 wind = mesh.material.parameters[0];
    const vec2 range = mesh.material.parameters[2].xy;
    const float changed = smoothstep(range.x, range.y,
                                     distance(mesh.object_position, mesh.material.parameters[1].xyz));
    const float size = distance(vertex.position, mesh.object_position) / max(length(mesh.position), 1e-4);
    const float height = 1.0 - mesh.uv.y;
    const float bent = mix(height * height, bent_in_parts(height, mesh.material.parameters[3].x), changed);
    change_with_distance(mesh, changed, size, bent, vertex);

    const float blade_length = height > 0.0 ? mesh.position.y / height : 0.0;
    const float bend = size * blade_length * blade_length * bent; // the more the higher; roots stay where they are
    vertex.position += vec3(wind.x, -0.25, wind.z) * gust_at(mesh.object_position.xz, wind, mesh.time) * bend;
    vertex.position = mix(vertex.position, mesh.object_position, changed * (1.0 - mesh.tint.a));
    // Lit mostly like the ground it grows on: single blades would flicker.
    vertex.normal = normalize(vec3(0.0, 1.0, 0.0) + 0.35 * vertex.normal);
}
