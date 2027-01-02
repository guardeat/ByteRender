// What a surface of the program's own works with (bytee_render_add_surface() in CMake). Its file defines
//
//     void make_surface(SurfacePoint point, inout Surface surface)
//
// which is called for every pixel. `surface` arrives as the material describes it, textures included: change what
// should be different. Lights, shadows and reflections are then added as for any other material. Nothing needs to be
// included; the program's own headers can be.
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
    float distance; // from the camera, in world units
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

// The direction a normal map has at `uv`, for tangent_to_world(). Maps of two channels (BC5) leave out z, which follows
// from the others.
vec3 sample_normal(uint texture_index, vec2 uv) {
    const vec3 texel = sample_texture(texture_index, uv).xyz;
    const vec2 direction = texel.xy * 2.0 - 1.0;
    return vec3(direction, texel.z > 0.0 ? texel.z * 2.0 - 1.0 : sqrt(max(1.0 - dot(direction, direction), 0.0)));
}

// `direction`: as in a normal map, x along the tangent, z away from the surface.
vec3 tangent_to_world(SurfacePoint point, vec3 direction) {
    vec3 tangent = point.tangent.xyz - point.normal * dot(point.normal, point.tangent.xyz);
    if (dot(tangent, tangent) < 1e-12) { // it points along the normal: any direction will do
        tangent = cross(point.normal, abs(point.normal.x) < 0.5 ? vec3(1.0, 0.0, 0.0) : vec3(0.0, 1.0, 0.0));
    }
    tangent = normalize(tangent);
    const vec3 bitangent = cross(point.normal, tangent) * point.tangent.w;
    return normalize(tangent * direction.x + bitangent * direction.y + point.normal * direction.z);
}

#endif
