// What all kinds of surfaces have in common: inputs, and the light they send to the camera.
#include "bytee/bindless.glsl"
#include "lighting.glsl"
#include "scene.glsl"
#include "sky.glsl"
#include "sun_shadow.glsl"

layout(location = 0) in vec3 in_position;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec4 in_tangent;
layout(location = 3) in vec2 in_uv;
layout(location = 4) flat in vec4 in_tint;
layout(location = 5) flat in uint in_material;
layout(location = 6) flat in float in_mirrored; // -1: shows the backs of its triangles
layout(location = 0) out vec4 out_light;

vec4 sample_material(uint texture_index) {
    return bytee_sample_2d(texture_index, pc.view.material_sampler, in_uv);
}

// Of the side that is seen.
vec3 seen_normal() {
    return normalize(in_normal) * (gl_FrontFacing ? in_mirrored : -in_mirrored);
}

float opacity_of(Material material) {
    return material.opacity * sample_material(material.base_color_texture).a * in_tint.a;
}

vec3 mapped_normal(Material material, vec3 normal) {
    vec3 mapped = sample_material(material.normal_texture).xyz * 2.0 - 1.0;
    mapped.xy *= material.normal_strength;
    const vec3 tangent = normalize(in_tangent.xyz - normal * dot(normal, in_tangent.xyz));
    const vec3 bitangent = cross(normal, tangent) * in_tangent.w;
    return normalize(tangent * mapped.x + bitangent * mapped.y + normal * mapped.z);
}

// From the point and spot lights that reach this pixel.
vec3 reflect_lights(Surface surface, vec3 mesh_normal, float depth) {
    vec3 sum = vec3(0.0);
    if (pc.view.light_count == 0) {
        return sum;
    }
    const uint tile = light_tile(gl_FragCoord.xy, pc.view.picture_size);
    const uint slice = pc.view.light_grid.slices[light_slice(depth, pc.view.near_depth)];
    const uint first = slice & 0xFFFFu;
    const uint last = slice >> 16;
    if (first > last) {
        return sum;
    }
    for (uint word = first / 32; word <= last / 32; ++word) {
        uint bits = pc.view.light_grid.tiles[tile][word] & light_range(word, first, last);
        while (bits != 0) {
            const Light light = pc.view.lights.at[word * 32 + findLSB(bits)];
            bits &= bits - 1;
            const vec3 offset = light.position - surface.position;
            const float distance = length(offset);
            const vec3 to_light = offset / max(distance, 1e-5);
            if (distance < light.range && dot(mesh_normal, to_light) > 0.0) {
                sum += reflect_light(surface, to_light) * light.color * light_left(light, to_light, distance);
            }
        }
    }
    return sum;
}

vec3 light_to_camera(Material material) {
    const vec3 mesh_normal = seen_normal();
    const vec3 base_color =
        material.base_color * sample_material(material.base_color_texture).rgb * in_tint.rgb;
    const vec4 metallic_roughness = sample_material(material.metallic_roughness_texture);
    const vec3 normal = mapped_normal(material, mesh_normal);
    const Surface surface =
        make_surface(in_position, normal, normalize(pc.view.camera_position - in_position), base_color,
                     material.metallic * metallic_roughness.b,
                     widened_roughness(material.roughness * metallic_roughness.g, normal));

    const Sky sky = pc.view.sky.sky;
    const SkyLight sky_light = pc.view.sky_light.light;

    vec3 light = reflect_light(surface, sky.to_sun) * sky_light.sun_light;
    if (dot(mesh_normal, sky.to_sun) <= 0.0) {
        light = vec3(0.0); // a normal map cannot let the sun shine through
    } else if (light != vec3(0.0)) {
        light *= sunlight_at(in_position, mesh_normal, 1.0 / gl_FragCoord.w);
    }
    light += reflect_lights(surface, mesh_normal, 1.0 / gl_FragCoord.w);
    const vec3 mirrored = mirrored_part(surface);
    light += light_from_around(sky_light, normal) * surface.diffuse * (1.0 - mirrored);
    light += mirrored_sky(sky, sky_light, reflect(-surface.to_camera, normal), surface.roughness) * mirrored;
    light += material.emissive * sample_material(material.emissive_texture).rgb;
    return light;
}
