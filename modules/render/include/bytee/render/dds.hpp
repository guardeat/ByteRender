#pragma once

#include <bytee/core/result.hpp>
#include <bytee/render/texture.hpp>

#include <cstddef>
#include <span>

namespace bytee::render {

// What a DDS file says about its picture, for Assets::add_texture(). DDS is what texture tools write compressed
// pictures to, with their mips:
//
//     const auto texture = render::read_dds(file, render::TextureContent::Color);   // `file`: all its bytes
//     const auto id = texture ? assets.add_texture(*texture) : ...;
//
// Nothing is copied: the result points into `file`. `content` is the caller's to say, because files are often wrong
// about it. Fails with InvalidArgument (not a DDS file, or a broken one) or NotSupported (a format that TextureFormat
// does not have; cubes, arrays and volumes).
[[nodiscard]] core::Result<TextureDesc> read_dds(std::span<const std::byte> file, TextureContent content);

} // namespace bytee::render
