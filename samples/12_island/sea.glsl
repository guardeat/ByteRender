#include "noise.glsl"
#include "waves.glsl"

// How ripples tilt the surface. They run in two directions, so nothing repeats. `texel`: what one pixel covers; what is
// smaller is left out, or it would flicker.
vec2 ripples_at(vec2 place, float time, float texel) {
    vec2 slope = vec2(0.0);
    float turns = 0.9;
    float height = 0.1;
    vec2 wind = vec2(0.9, 0.5);
    for (int i = 0; i < 4; ++i) {
        const float left = height * (1.0 - smoothstep(0.15, 0.6, texel * turns));
        if (left > 0.0) {
            slope += left * noise_at((place + wind * time) * turns).yz;
        }
        place = mat2(0.8, 0.6, -0.6, 0.8) * place; // another grid for each size
        wind = vec2(-wind.y, wind.x) * 0.8;
        turns *= 2.1;
        height *= 0.8;
    }
    return slope;
}

// Every pixel computes its own waves: the mesh is far too coarse for how light plays on them. base_color: deep water;
// parameters[0]: see waves.glsl; [1]: color of shallow water.
void make_surface(SurfacePoint point, inout Surface surface) {
    const vec3 size = point.material.parameters[0].xyz;
    const vec2 place = point.position.xz;
    const float texel = length(fwidth(place));
    const vec2 rest = place - waves_at(place, size, point.time, texel * 2.0).offset.xz;
    const Wave wave = waves_at(rest, size, point.time, texel * 2.0);
    const vec2 ripples = ripples_at(place, point.time, texel);
    // Calmer here, rougher there, and calm far away: seen from above, even waves would be a pattern.
    const float calm = noise_at(place * 0.031 + point.time * 0.02).x * noise_at(place.yx * 0.013).x;
    const float tilt = mix(1.0, 0.25, smoothstep(0.1, 0.45, calm)) * exp(-point.distance / 130.0);
    surface.normal = normalize(vec3(wave.normal.x * tilt - ripples.x, 1.0, wave.normal.z * tilt - ripples.y));
    // What is too far away to be seen as waves makes the sea look rougher.
    surface.roughness += 0.3 * smoothstep(0.02, 0.6, texel);

    const float depth = max(point.position.y - land_height_at(place), 0.0);
    const float clear = exp(-0.55 * depth);
    const float crest = smoothstep(0.1, 1.6, wave.offset.y / size.x) * exp(-point.distance / 70.0);
    surface.base_color = mix(surface.base_color, point.material.parameters[1].rgb, max(clear, 0.35 * crest));

    // Foam: where the sea runs out on the sand, and on the highest crests.
    const float bubbles = noise_at(rest * 1.9 + point.time * 0.15).x * 0.4 +
                          noise_at(rest.yx * 5.3 - point.time * 0.25).x * 0.35 + noise_at(rest * 14.0).x * 0.25;
    const float line = depth + 0.12 * sin(point.time * 0.9 + place.x * 0.15 + place.y * 0.1);
    const float shore = 1.0 - smoothstep(0.05, 0.55, line);
    const float top = 0.3 * smoothstep(1.1, 1.9, wave.offset.y / size.x) * (1.0 - smoothstep(0.1, 0.5, texel));
    const float foam = smoothstep(0.55, 0.8, bubbles * 0.75 + max(shore * 0.6, top));
    surface.base_color = mix(surface.base_color, vec3(0.85), foam);
    surface.roughness = mix(surface.roughness, 0.9, foam);

    const float grazing = pow(1.0 - clamp(dot(surface.normal, point.to_camera), 0.0, 1.0), 4.0);
    const float body = 1.0 - exp(-1.1 * depth);
    surface.opacity = max(max(mix(0.1, 0.97, body), grazing), foam * 0.9) * smoothstep(0.0, 0.06, depth);
}
