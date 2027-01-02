// The light a surface sends to the camera.
#include "light_shadow.glsl"
#include "lighting.glsl"
#include "sky.glsl"
#include "sun_shadow.glsl"

// From the point and spot lights that reach this pixel.
vec3 reflect_lights(Reflector reflector, vec3 mesh_normal, float depth) {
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
            const vec3 offset = light.position - reflector.position;
            const float distance = length(offset);
            const vec3 to_light = offset / max(distance, 1e-5);
            if (distance < light.range && dot(mesh_normal, to_light) > 0.0) {
                float left = light_left(light, to_light, distance);
                if (light.shadow_map_count > 0 && left > 0.0) {
                    left *= lamplight_at(light, reflector.position, mesh_normal, to_light, distance);
                }
                sum += reflect_light(reflector, to_light) * light.color * left;
            }
        }
    }
    return sum;
}

// Alpha: the part of it that comes straight from somewhere. The rest is from all around, where things stand in its way
// (ambient_occlusion.glsl).
vec4 light_to_camera(SurfacePoint point, Surface seen) {
    const Reflector reflector = make_reflector(point.position, seen.normal, point.to_camera, seen.base_color,
                                               seen.metallic, widened_roughness(seen.roughness, seen.normal));
    const Sky sky = pc.view.sky.sky;
    const SkyLight sky_light = pc.view.sky_light.light;

    vec3 light = reflect_light(reflector, sky.to_sun) * sky_light.sun_light;
    if (dot(point.normal, sky.to_sun) <= 0.0) {
        light = vec3(0.0); // a normal map cannot let the sun shine through
    } else if (light != vec3(0.0)) {
        light *= sunlight_at(point.position, point.normal, 1.0 / gl_FragCoord.w);
    }
    light += reflect_lights(reflector, point.normal, 1.0 / gl_FragCoord.w);
    light += seen.emissive;
    const vec3 mirrored = mirrored_part(reflector);
    vec3 from_around = light_from_around(sky_light, seen.normal) * reflector.diffuse * (1.0 - mirrored);
    from_around += mirrored_sky(sky, sky_light, reflect(-reflector.to_camera, seen.normal), reflector.roughness) * mirrored;
    const float straight = dot(light, vec3(1.0));
    return vec4(light + from_around, straight / max(straight + dot(from_around, vec3(1.0)), 1e-6));
}
