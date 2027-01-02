// Takes everything from the material's parameters: base color, emissive (w: per second of the frame's time), normal (if
// w is 1).

void make_surface(SurfacePoint point, inout Surface surface) {
    const Material material = point.material;
    surface.base_color = material.parameters[0].rgb;
    surface.emissive = material.parameters[1].rgb * (1.0 + material.parameters[1].w * point.time);
    if (material.parameters[2].w == 1.0) {
        surface.normal = material.parameters[2].xyz;
    }
}
