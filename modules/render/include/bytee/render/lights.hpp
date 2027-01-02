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

// The strength of the lights below is for a distance of 1; it is a quarter at twice the distance, and fades to nothing
// at `range`. A short range keeps many lights fast: only what lies within it is lit. A picture can have 1024 of them;
// the report says if there were more.
//
// They cast shadows only where asked to, because those are not free: everything within `range` is drawn again, once for
// a spot light and six times, in every direction, for a point light (and for spot lights wider than 60 degrees to each
// side). That happens once per frame, however many views there are. RendererDesc::max_light_shadow_maps says how many
// can have them.

struct PointLight {
    math::Vec3 position;
    math::Vec3 color{1.0f, 1.0f, 1.0f}; // linear
    float intensity = 1.0f;
    float range = 10.0f;
    bool casts_shadows = false;
    float shadow_start =
        0.1f; // what is nearer to the light throws no shadow: the glass of a lamp, the hand that holds it
};

struct SpotLight {
    math::Vec3 position;
    math::Vec3 direction{0.0f, -1.0f, 0.0f}; // the way its light travels; any length but 0
    math::Vec3 color{1.0f, 1.0f, 1.0f};      // linear
    float intensity = 1.0f;
    float range = 10.0f;
    float inner_angle = 0.3f; // radians from the direction: full light within
    float outer_angle = 0.5f; // none beyond
    bool casts_shadows = false;
    float shadow_start = 0.1f; // as for PointLight
};

} // namespace bytee::render
