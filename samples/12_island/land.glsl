#ifndef ISLAND_LAND_GLSL
#define ISLAND_LAND_GLSL

// How high the land is, below the sea too; the calm sea is at 0. land_height_at() in land.cpp is the same.
float land_height_at(vec2 place) {
    const float inland = 1.0 - length(place / vec2(66.0, 56.0)) + 0.06 * sin(place.x * 0.09 + 1.0) +
                         0.05 * sin(place.y * 0.11 - place.x * 0.05); // 0 about at the shore
    const float hills = sin(place.x * 0.10 + 0.5) * sin(place.y * 0.12 + 1.7) +
                        0.5 * sin(place.x * 0.21 - place.y * 0.17);
    return max(inland * 7.0, -12.0) + 1.3 * smoothstep(0.15, 0.6, inland) * hills;
}

#endif
