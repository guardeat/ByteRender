#include "default_textures.hpp"

#include "texture_upload.hpp"

#include <bytee/render/detail/keep.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace bytee::render::detail {

namespace {

core::Result<gpu::Texture> create_pixel(gpu::Device& device, const std::array<std::uint8_t, 4>& rgba,
                                        std::string_view name) {
    return upload_texture(device, {.width = 1,
                                   .height = 1,
                                   .pixels = std::as_bytes(std::span{rgba}),
                                   .content = TextureContent::Data,
                                   .debug_name = name});
}

} // namespace

core::Result<DefaultTextures> create_default_textures(gpu::Device& device) {
    DefaultTextures textures;
    BYTEE_TRY(keep(textures.white, create_pixel(device, {0xFF, 0xFF, 0xFF, 0xFF}, "white")));
    BYTEE_TRY(keep(textures.flat_normal, create_pixel(device, {0x80, 0x80, 0xFF, 0xFF}, "flat normal")));
    return textures;
}

} // namespace bytee::render::detail
