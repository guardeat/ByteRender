// What a sky looks like, and what light comes from it. Needs bytee/bindless.glsl.
#include "sky_types.glsl"

// How much of red, green and blue the air scatters on the way straight up: blue the most.
const vec3 k_scattered_by_air = vec3(0.046, 0.108, 0.265);
const float k_scattered_by_haze = 0.12;
const vec3 k_absorbed_by_ozone = vec3(0.02, 0.06, 0.003); // without it evenings would be green

// How much more air than straight up lies in a direction (`up`: its y).
float air_mass(float up) {
    return 1.15 / (max(up, 0.0) + 0.15);
}

vec3 scattered(Sky sky) {
    return k_scattered_by_air + k_scattered_by_haze * sky.haze;
}

// What is left of the sun's light on its way, compared with a sun straight above.
vec3 left_of_sun_light(Sky sky) {
    return exp(-(scattered(sky) + k_absorbed_by_ozone) * (air_mass(sky.to_sun.y) - 1.0));
}

// The sun's light on the ground. All of it from straight above; red when it comes in low; none from below the horizon.
vec3 arriving_sun_light(Sky sky) {
    if (sky.kind != k_sky_air) {
        return sky.sun_light;
    }
    return sky.sun_light * left_of_sun_light(sky) * smoothstep(-0.02, 0.04, sky.to_sun.y);
}

// Light scattered once, to where the direction points above the horizon.
vec3 air_color(Sky sky, vec3 direction) {
    const vec3 all = scattered(sky);
    const float towards_sun = dot(direction, sky.to_sun);
    const float by_air = 0.75 * (1.0 + towards_sun * towards_sun);
    const float k_forward = 0.76; // haze sends light mostly on ahead: the glow around the sun (Henyey-Greenstein)
    const float by_haze = (1.0 - k_forward * k_forward) /
                          pow(1.0 + k_forward * k_forward - 2.0 * k_forward * towards_sun, 1.5);
    const vec3 color = (k_scattered_by_air * by_air + k_scattered_by_haze * sky.haze * by_haze) / all;

    // Light seen near the horizon went through more air before it was scattered, too.
    const float path = mix(1.0, 0.25, sqrt(max(direction.y, 0.0)));
    const vec3 sun_light = sky.sun_light * pow(left_of_sun_light(sky), vec3(path));
    const float dusk = smoothstep(-0.25, 0.1, sky.to_sun.y);
    const vec3 k_night = vec3(0.002, 0.003, 0.006);
    return color * (1.0 - exp(-all * air_mass(direction.y))) * sun_light * dusk + k_night;
}

vec3 ground_color(Sky sky, vec3 direction) {
    const vec3 horizon = air_color(sky, normalize(vec3(direction.x, 0.0, direction.z) + vec3(0.0, 1e-4, 0.0)));
    const vec3 light = arriving_sun_light(sky) * max(sky.to_sun.y, 0.0) + air_color(sky, vec3(0.0, 1.0, 0.0));
    return mix(sky.color * light, horizon, exp(direction.y * 12.0)); // far away the air hides the ground
}

// `blur`: 0 to 1, for textures: how large a part of the sky is averaged. The sun itself is not in it.
vec3 sky_color(Sky sky, vec3 direction, float blur) {
    if (sky.kind == k_sky_plain) {
        return sky.color;
    }
    if (sky.kind == k_sky_texture) {
        const float last_level = float(textureQueryLevels(bytee_textures_cube[sky.texture_index]) - 1);
        return bytee_sample_cube_lod(sky.texture_index, sky.sampler_index, direction, blur * last_level).rgb *
               sky.intensity;
    }
    return (direction.y >= 0.0 ? air_color(sky, direction) : ground_color(sky, direction)) * sky.intensity;
}

// All light on a matte surface, as the color of a white one. (The light's spherical harmonics up to the second order,
// folded with the cosine; Ramamoorthi and Hanrahan.)
vec3 light_from_around(SkyLight light, vec3 normal) {
    const vec3 linear = light.linear[0] * normal.x + light.linear[1] * normal.y + light.linear[2] * normal.z;
    const vec3 squares = light.squares[0] * normal.x * normal.x + light.squares[1] * normal.y * normal.y +
                         light.squares[2] * normal.z * normal.z +
                         2.0 * (light.squares[3] * normal.x * normal.y + light.squares[4] * normal.y * normal.z +
                                light.squares[5] * normal.z * normal.x);
    return max(light.average + 2.0 * linear + 0.625 * (3.0 * squares - light.average), vec3(0.0));
}

// What a surface mirrors: sharp if it is smooth, and close to what a matte one gets if it is rough.
vec3 mirrored_sky(Sky sky, SkyLight light, vec3 direction, float roughness) {
    return mix(sky_color(sky, direction, roughness * 0.7), light_from_around(light, direction), roughness * roughness);
}
