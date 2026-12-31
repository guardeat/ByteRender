#version 460
#extension GL_GOOGLE_include_directive : require
#include "bytee/bindless.glsl"
#include "scene.glsl"

layout(location = 0) in vec2 in_uv;
layout(location = 1) flat in float in_opacity;
layout(location = 2) flat in uint in_material;

void main() {
    const Material material = pc.view.materials.at[in_material];
    const float alpha = bytee_sample_2d(material.base_color_texture, pc.view.material_sampler, in_uv).a;
    if (material.opacity * alpha * in_opacity < material.alpha_cutoff) {
        discard;
    }
}
