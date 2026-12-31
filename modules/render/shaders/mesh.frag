#version 460
#extension GL_GOOGLE_include_directive : require
#include "mesh_surface.glsl"

void main() {
    out_light = vec4(light_to_camera(pc.view.materials.at[in_material]), 1.0);
}
