#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace bytee::render {

enum class TextureContent : std::uint8_t {
    Color, // sRGB, as painted: base color, emissive
    Data,  // numbers: normals, metallic and roughness
};

// What Assets::add_texture() reads; nothing is kept. Smaller versions for the distance (mips) are made from it.
struct TextureDesc {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::span<const std::byte> pixels; // RGBA, 8 bits each, top row first, no gaps
    TextureContent content = TextureContent::Color;
    std::string_view debug_name;
};

} // namespace bytee::render
