#pragma once

#include <bytee/math/vec.hpp>
#include <bytee/render/ids.hpp>

#include <string_view>

namespace bytee::render {

// What a surface is made of (metallic-roughness, as in glTF). A texture multiplies the number next to it.
struct MaterialDesc {
    math::Vec3 base_color{1.0f, 1.0f, 1.0f}; // linear, see srgb(); of metals, the color of their reflections
    TextureId base_color_texture;
    float metallic = 0.0f;                // 0: wood, stone, plastic; 1: metal
    float roughness = 0.7f;               // 0: a mirror; 1: chalk
    TextureId metallic_roughness_texture; // green: roughness, blue: metallic
    TextureId normal_texture;             // tangent space, green up
    float normal_strength = 1.0f;
    math::Vec3 emissive; // light it gives off, as seen; lights nothing else
    TextureId emissive_texture;
    std::string_view debug_name;
};

} // namespace bytee::render
