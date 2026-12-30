#include "sky_types.glsl"

layout(push_constant, scalar) uniform PushConstants {
    SkyData sky;
    vec3 forward; // from the camera to the center of the picture
    vec3 right;   // from there to its right edge
    vec3 up;      // and to its top
} pc;
