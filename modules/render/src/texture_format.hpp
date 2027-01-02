#pragma once

#include <bytee/gpu/format.hpp>
#include <bytee/render/texture.hpp>

#include <cstdint>
#include <optional>

namespace bytee::render::detail {

[[nodiscard]] gpu::Format to_gpu(TextureFormat format, TextureContent content) noexcept;

struct FormatAndContent {
    TextureFormat format = TextureFormat::Rgba8;
    TextureContent content = TextureContent::Color;
};
// Of a texture that was made from a TextureDesc.
[[nodiscard]] FormatAndContent from_gpu(gpu::Format format) noexcept;

// Bytes `desc` needs for all its mips. None: such a texture is impossible, because of its size or its number of mips.
[[nodiscard]] std::optional<std::uint64_t> pixels_size(const TextureDesc& desc) noexcept;

} // namespace bytee::render::detail
