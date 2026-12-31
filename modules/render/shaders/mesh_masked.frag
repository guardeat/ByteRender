#version 460
#extension GL_GOOGLE_include_directive : require
#include "mesh_surface.glsl"

void main() {
    const Material material = pc.view.materials.at[in_material];
    // The edge, one pixel wide: how much of the pixel is there. Alpha to coverage gives it as many of its samples.
    const float opacity = opacity_of(material);
    const float there = clamp((opacity - material.alpha_cutoff) / max(fwidth(opacity), 1e-4) + 0.5, 0.0, 1.0);
    const vec3 light = light_to_camera(material); // before leaving: neighbors need its derivatives
    if (there < (pc.view.sample_count == 1 ? 0.5 : 1e-3)) {
        discard;
    }
    out_light = vec4(light, there);
}
