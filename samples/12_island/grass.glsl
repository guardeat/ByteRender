// Blades are dark between the others and bright at their tips. uv.y: 1 at the root, 0 at the tip.
void make_surface(SurfacePoint point, inout Surface surface) {
    const float height = 1.0 - point.uv.y;
    surface.base_color *= mix(0.3, 1.25, height * height * 0.6 + height * 0.4);
    surface.base_color = mix(surface.base_color, surface.base_color * vec3(1.35, 1.1, 0.6), height * 0.5);
}
