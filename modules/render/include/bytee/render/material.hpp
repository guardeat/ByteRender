#pragma once

#include <bytee/math/vec.hpp>
#include <bytee/render/ids.hpp>
#include <bytee/render/surface.hpp>

#include <array>
#include <cstdint>
#include <string_view>

namespace bytee::render {

// What opacity means: that of the material, times its base color texture's alpha, times the object's tint.w.
enum class AlphaMode : std::uint8_t {
    Opaque,      // nothing
    Masked,      // there where it reaches alpha_cutoff, not there elsewhere: leaves, fences
    Transparent, // how much of what is behind is hidden: glass, smoke. Throws no shadow, and costs more: use it
                 // sparingly
};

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
    AlphaMode alpha_mode = AlphaMode::Opaque;
    float opacity = 1.0f;      // 0: not drawn if Transparent, whatever its surface makes of it
    float alpha_cutoff = 0.5f; // of AlphaMode::Masked
    bool two_sided = false;    // seen from behind, too: leaves, cloth
    // How it looks beyond that, if the program has a function for it: one of RendererDesc::surfaces.
    SurfaceId surface;
    std::array<math::Vec4, 4> parameters; // for that function; they mean what it makes of them
    // How far the surface moves vertices at most, in world units; it cannot move them farther. Objects count as so much
    // larger when it is decided what is in view: no more than needed. Above 0 if the surface moves vertices.
    float max_offset = 0.0f;
    std::string_view debug_name; // for error messages; not kept
};

} // namespace bytee::render
