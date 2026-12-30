#pragma once

#include <bytee/math/vec.hpp>

namespace bytee::render {

// Intensity 1 of any light: a white surface facing it appears white.

struct Sun {
    math::Vec3 direction{-0.4f, -1.0f, -0.3f}; // the way its light travels; any length but 0
    math::Vec3 color{1.0f, 1.0f, 1.0f};        // linear
    float intensity = 1.0f;
    // How far from the camera its shadows reach; 0: none. The nearer they end, the sharper they are.
    float shadow_distance = 100.0f;
};

} // namespace bytee::render
