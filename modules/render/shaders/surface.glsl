// What a surface of the program's own works with (bytee_render_add_surface() in CMake). Its file defines
//
//     void make_surface(SurfacePoint point, inout Surface surface)
//
// which is called for every pixel. `surface` arrives as the material describes it, textures included: change what should
// be different. Lights, shadows and reflections are then added as for any other material. Nothing needs to be included;
// the program's own headers can be.
#ifndef BYTEE_RENDER_SURFACE_GLSL
#define BYTEE_RENDER_SURFACE_GLSL

#include "bytee/bindless.glsl"
#include "scene.glsl"

// The place that is looked at.
struct SurfacePoint {
    vec3 position;  // in the world
    vec3 normal;    // the mesh's, of the side that is seen; length 1
    vec4 tangent;   // to where u grows; w: which way the bitangent goes
    vec3 to_camera; // length 1
    vec2 uv;
    vec4 tint;         // the object's
    float time;        // Frame::time
    Material material; // its numbers, `parameters` are free to use; textures: see sample_texture()
};

struct Surface {
    vec3 base_color;
    float metallic;
    float roughness;
    vec3 normal;   // in the world
    vec3 emissive; // light it gives off
    float opacity; // means what the material's alpha_mode says
};

// `texture_index`: point.material's base_color_texture, metallic_roughness_texture, normal_texture or emissive_texture.
// What a surface uses them for is its own business.
vec4 sample_texture(uint texture_index, vec2 uv) {
    return bytee_sample_2d(texture_index, pc.view.material_sampler, uv);
}

// `direction`: as in a normal map, x along the tangent, z away from the surface.
vec3 tangent_to_world(SurfacePoint point, vec3 direction) {
    const vec3 tangent = normalize(point.tangent.xyz - point.normal * dot(point.normal, point.tangent.xyz));
    const vec3 bitangent = cross(point.normal, tangent) * point.tangent.w;
    return normalize(tangent * direction.x + bitangent * direction.y + point.normal * direction.z);
}

#endif
