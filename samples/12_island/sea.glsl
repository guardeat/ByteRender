#include "waves.glsl"

// Waves too small for the mesh, and water that is clearer seen from above. parameters[0]: see waves.glsl; [1]: color of
// crests, and how high the calm sea is.
void make_surface(SurfacePoint point, inout Surface surface) {
    const vec3 size = point.material.parameters[0].xyz;
    const Wave ripples = waves_at(point.position.zx, size * vec3(0.05, 0.09, 1.0), point.time);
    surface.normal = point.normal + vec3(ripples.normal.x, 0.0, ripples.normal.z) * 8.0 / (8.0 + point.distance);
    const vec4 crest_color_and_level = point.material.parameters[1];
    const float crest = smoothstep(-0.5, 1.2, (point.position.y - crest_color_and_level.w) / size.x);
    surface.base_color = mix(surface.base_color, crest_color_and_level.rgb, crest);
    surface.opacity = mix(0.75, 0.98, pow(1.0 - clamp(dot(point.normal, point.to_camera), 0.0, 1.0), 2.0));
}
