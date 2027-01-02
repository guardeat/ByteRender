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

// How the pixels are stored. The compressed ones (BC) stay so on the GPU: they need less memory and are read faster,
// for a little quality. Tools make them (texconv, Compressonator, nvtt_export), not the library: that takes too long
// while a game loads. They consist of blocks of 4 x 4 pixels.
enum class TextureFormat : std::uint8_t {
    Rgba8, // 4 bytes per pixel: RGBA, 8 bits each
    Bc1,   // 1/2 byte: RGB; alpha is 0 or 1
    Bc3,   // 1 byte: RGBA
    Bc5,   // 1 byte: red and green, for normal maps (blue is computed); TextureContent::Data only
    Bc7,   // 1 byte: RGBA, looks best
};

// What Assets::add_texture() reads; nothing is kept. read_dds() makes one from a file.
struct TextureDesc {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::span<const std::byte> pixels; // top row first, no gaps
    TextureContent content = TextureContent::Color;
    TextureFormat format = TextureFormat::Rgba8;
    // Smaller versions for the distance (mips), each half as large: how many `pixels` has, itself included, the largest
    // first, one after the other. 1: of Rgba8 the library makes the others; compressed textures have none then, and
    // flicker far away.
    std::uint32_t mip_count = 1;
    std::string_view debug_name;
};

} // namespace bytee::render
