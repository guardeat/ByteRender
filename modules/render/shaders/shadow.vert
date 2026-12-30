#version 460
#extension GL_GOOGLE_include_directive : require
#include "scene.glsl"

#include "instance.glsl"

// Meshes as the sun sees them: only where they are matters.
void main() {
    const vec3 position = to_world(visible_instance(gl_InstanceIndex), pc.positions.at[gl_VertexIndex]);
    gl_Position = pc.view.view_projection * vec4(position, 1.0);
}
