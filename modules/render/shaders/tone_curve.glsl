// How bright light becomes at most 1. Up to k_start it stays as it is; brighter light approaches 1 without reaching it.
// After Khronos' "PBR Neutral" curve.
const float k_start = 0.8;
const float k_room = 1.0 - k_start;

float compress_peak(float peak) {
    return peak <= k_start ? peak : 1.0 - k_room * k_room / (peak - k_start + k_room);
}

// The other way around.
float expand_peak(float peak) {
    return peak <= k_start ? peak : k_start - k_room + k_room * k_room / max(1.0 - peak, 1e-6);
}

float peak_of(vec3 color) {
    return max(color.r, max(color.g, color.b));
}
