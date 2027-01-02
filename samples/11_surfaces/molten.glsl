#include "noise.glsl"

// Rock with glowing cracks that slowly move. parameters[0]: color of the glow, and how large the pattern is.
void make_surface(SurfacePoint point, inout Surface surface) {
    const vec4 glow = point.material.parameters[0];
    const float height = clouds(point.position * glow.w + vec3(0.0, point.time * 0.15, 0.0));
    const float crack = 1.0 - smoothstep(0.0, 0.09, abs(height - 0.5));
    surface.emissive += glow.rgb * crack * crack;
    surface.roughness = mix(surface.roughness, 0.3, crack);
}
