#include "noise.glsl"

// Comes and goes with a burning edge; its shadow, too. For AlphaMode::Masked. parameters[0]: color of the edge.
void make_surface(SurfacePoint point, inout Surface surface) {
    const float gone = 0.5 - 0.5 * cos(point.time * 0.8);
    const float left = clouds(point.position * 2.5) - mix(0.1, 0.9, gone);
    surface.opacity = left * 4.0 + point.material.alpha_cutoff;
    surface.emissive += point.material.parameters[0].rgb * (1.0 - smoothstep(0.0, 0.06, left));
}
