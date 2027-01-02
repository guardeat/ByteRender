// Fragment shaders of meshes, one per kind of material. Before this is included, one of OPAQUE, MASKED, TRANSPARENT and
// SHADOW is defined, and OWN_SURFACE if there is a make_surface() (surface.glsl).
#include "surface.glsl"

layout(location = 0) in vec3 in_position;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec4 in_tangent;
layout(location = 3) in vec2 in_uv;
layout(location = 4) flat in vec4 in_tint;
layout(location = 5) flat in uint in_material;
layout(location = 6) flat in float in_mirrored; // -1: shows the backs of its triangles

SurfacePoint point_here() {
    SurfacePoint point;
    point.position = in_position;
    point.normal = normalize(in_normal) * (gl_FrontFacing ? in_mirrored : -in_mirrored);
    point.tangent = in_tangent;
    const vec3 to_camera = pc.view.camera_position - in_position;
    point.distance = length(to_camera);
    point.to_camera = to_camera / point.distance;
    point.uv = in_uv;
    point.tint = in_tint;
    point.time = pc.view.time;
    point.material = pc.view.materials.at[in_material];
    return point;
}

Surface surface_at(SurfacePoint point) {
    const Material material = point.material;
    const vec4 color = sample_texture(material.base_color_texture, point.uv);
    const vec4 metallic_roughness = sample_texture(material.metallic_roughness_texture, point.uv);
    vec3 normal = sample_normal(material.normal_texture, point.uv);
    normal.xy *= material.normal_strength;

    Surface surface;
    surface.base_color = material.base_color * color.rgb * point.tint.rgb;
    surface.metallic = material.metallic * metallic_roughness.b;
    surface.roughness = material.roughness * metallic_roughness.g;
    surface.normal = tangent_to_world(point, normal);
    surface.emissive = material.emissive * sample_texture(material.emissive_texture, point.uv).rgb;
    surface.opacity = material.opacity * color.a * point.tint.a;
#ifdef OWN_SURFACE
    make_surface(point, surface);
    surface.normal = normalize(surface.normal);
#endif
    return surface;
}

#ifdef SHADOW

void main() {
    const SurfacePoint point = point_here();
    if (surface_at(point).opacity < point.material.alpha_cutoff) {
        discard;
    }
}

#else

#include "light_format.glsl"
#include "mesh_light.glsl"

// Alpha: the part that ambient occlusion leaves alone. Transparent surfaces add to it what they cover, as blending does
// it; masked ones need alpha for their edges, and are left alone.
layout(location = 0) out vec4 out_light;

void main() {
    const SurfacePoint point = point_here();
    const Surface surface = surface_at(point);
    const vec4 arriving = light_to_camera(point, surface);
    const vec3 light = storable(arriving.rgb);
#if defined(MASKED)
    // The edge, one pixel wide: how much of the pixel is there. Alpha to coverage gives it as many of its samples.
    const float k_least_width = 1e-4; // of the edge; it lies just below the cutoff, which is all there
    const float width = max(fwidth(surface.opacity), k_least_width);
    const float above = surface.opacity - point.material.alpha_cutoff + k_least_width * 0.5;
    const float there = clamp(above / width + 0.5, 0.0, 1.0);
    if (there < (pc.view.sample_count == 1 ? 0.5 : 1e-3)) { // last: neighbors need its derivatives
        discard;
    }
    out_light = vec4(light, there);
#elif defined(TRANSPARENT)
    out_light = vec4(light, clamp(surface.opacity, 0.0, 1.0));
#else
    out_light = vec4(light, arriving.a);
#endif
}

#endif
