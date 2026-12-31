#version 460
#extension GL_GOOGLE_include_directive : require
#include "mesh_surface.glsl"

void main() {
    const Material material = pc.view.materials.at[in_material];
    out_light = vec4(light_to_camera(material), opacity_of(material));
}
