#include "halves_common.glsl"

// Only the right half is there.
void make_surface(SurfacePoint point, inout Surface surface) {
    surface.opacity = is_right(point.uv) ? 1.0 : 0.0;
}
