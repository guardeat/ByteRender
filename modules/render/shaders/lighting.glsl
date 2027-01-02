// How a surface answers to light: Lambert's diffuse and a GGX highlight, energy shared between them as in glTF. A light
// of intensity 1 makes a white surface that faces it white: the 1 / pi of the usual formulas is part of the light.

struct Reflector {
    vec3 position;
    vec3 normal;
    vec3 to_camera;
    vec3 diffuse;  // color of the light that comes back scattered
    vec3 specular; // color of the light that is mirrored, seen straight on
    float roughness;
};

Reflector make_reflector(vec3 position, vec3 normal, vec3 to_camera, vec3 base_color, float metallic, float roughness) {
    Reflector reflector;
    reflector.position = position;
    reflector.normal = normal;
    reflector.to_camera = to_camera;
    reflector.diffuse = base_color * (1.0 - metallic);
    reflector.specular = mix(vec3(0.04), base_color, metallic);
    reflector.roughness = max(roughness, 0.045); // a perfect mirror would show no highlight at all
    return reflector;
}

// Where the normal turns within a pixel, highlights are smaller than the pixel and would flicker: such surfaces count
// as rougher. After Tokuyoshi and Kaplanyan, "Improved Geometric Specular Antialiasing".
float widened_roughness(float roughness, vec3 normal) {
    const vec3 across = dFdx(normal);
    const vec3 down = dFdy(normal);
    const float variance = min(0.5 * (dot(across, across) + dot(down, down)), 0.18);
    const float alpha = roughness * roughness;
    return sqrt(sqrt(min(alpha * alpha + variance, 1.0)));
}

// Light that reaches the camera from a light of intensity 1.
vec3 reflect_light(Reflector reflector, vec3 to_light) {
    const float n_dot_l = dot(reflector.normal, to_light);
    if (n_dot_l <= 0.0) {
        return vec3(0.0);
    }
    const vec3 halfway = normalize(to_light + reflector.to_camera);
    const float n_dot_v = max(dot(reflector.normal, reflector.to_camera), 1e-4);
    const float n_dot_h = clamp(dot(reflector.normal, halfway), 0.0, 1.0);
    const float v_dot_h = clamp(dot(reflector.to_camera, halfway), 0.0, 1.0);

    const float alpha = reflector.roughness * reflector.roughness;
    const float alpha_squared = alpha * alpha;
    const float spread = n_dot_h * n_dot_h * (alpha_squared - 1.0) + 1.0;
    const float distribution = alpha_squared / (spread * spread);
    const float shadowing = 0.5 / (n_dot_l * sqrt(n_dot_v * n_dot_v * (1.0 - alpha_squared) + alpha_squared) +
                                   n_dot_v * sqrt(n_dot_l * n_dot_l * (1.0 - alpha_squared) + alpha_squared));
    const vec3 fresnel = reflector.specular + (1.0 - reflector.specular) * pow(1.0 - v_dot_h, 5.0);

    return (reflector.diffuse * (1.0 - fresnel) + distribution * shadowing * fresnel) * n_dot_l;
}

// The part of light from everywhere that is mirrored to the camera (Karis' fit).
vec3 mirrored_part(Reflector reflector) {
    const float n_dot_v = max(dot(reflector.normal, reflector.to_camera), 0.0);
    const vec4 r = reflector.roughness * vec4(-1.0, -0.0275, -0.572, 0.022) + vec4(1.0, 0.0425, 1.04, -0.04);
    const float edge = min(r.x * r.x, exp2(-9.28 * n_dot_v)) * r.x + r.y;
    const vec2 scale_bias = vec2(-1.04, 1.04) * edge + r.zw;
    return reflector.specular * scale_bias.x + scale_bias.y;
}
