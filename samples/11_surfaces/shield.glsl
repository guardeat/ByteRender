#include "noise.glsl"

// A force field: seen best at its edge, and where a wave runs over it. parameters[0]: color, and how fast.
void make_surface(SurfacePoint point, inout Surface surface) {
    const vec4 color_and_speed = point.material.parameters[0];
    const float edge = pow(1.0 - clamp(dot(point.normal, point.to_camera), 0.0, 1.0), 3.0);
    const float wave = pow(0.5 + 0.5 * sin(point.position.y * 7.0 - point.time * color_and_speed.w), 12.0);
    const float there = edge + wave * (0.1 + 0.4 * clouds(point.position * 3.0));
    surface.base_color = vec3(0.0);
    surface.emissive = color_and_speed.rgb * (1.0 + 2.0 * edge);
    surface.opacity = min(there, 0.9);
}
