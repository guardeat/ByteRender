#include "texture_format.hpp"

#include <bytee/gpu/texture.hpp>

namespace bytee::render::detail {

namespace {
constexpr std::uint32_t k_largest_side = 1u << 16; // no GPU goes beyond, and sizes in bytes cannot overflow
} // namespace

gpu::Format to_gpu(TextureFormat format, TextureContent content) noexcept {
    const bool is_color = content == TextureContent::Color;
    switch (format) {
    case TextureFormat::Rgba8: return is_color ? gpu::Format::RGBA8Srgb : gpu::Format::RGBA8Unorm;
    case TextureFormat::Bc1: return is_color ? gpu::Format::BC1Srgb : gpu::Format::BC1Unorm;
    case TextureFormat::Bc3: return is_color ? gpu::Format::BC3Srgb : gpu::Format::BC3Unorm;
    case TextureFormat::Bc5: return gpu::Format::BC5Unorm;
    case TextureFormat::Bc7: return is_color ? gpu::Format::BC7Srgb : gpu::Format::BC7Unorm;
    }
    return gpu::Format::Undefined;
}

FormatAndContent from_gpu(gpu::Format format) noexcept {
    const auto with = [format](TextureFormat result) {
        return FormatAndContent{.format = result,
                                .content = gpu::is_srgb_format(format) ? TextureContent::Color : TextureContent::Data};
    };
    switch (format) {
    case gpu::Format::BC1Unorm:
    case gpu::Format::BC1Srgb: return with(TextureFormat::Bc1);
    case gpu::Format::BC3Unorm:
    case gpu::Format::BC3Srgb: return with(TextureFormat::Bc3);
    case gpu::Format::BC5Unorm: return with(TextureFormat::Bc5);
    case gpu::Format::BC7Unorm:
    case gpu::Format::BC7Srgb: return with(TextureFormat::Bc7);
    default: return with(TextureFormat::Rgba8);
    }
}

std::optional<std::uint64_t> pixels_size(const TextureDesc& desc) noexcept {
    const core::Extent3D extent{.width = desc.width, .height = desc.height};
    const bool has_size =
        desc.width > 0 && desc.height > 0 && desc.width <= k_largest_side && desc.height <= k_largest_side;
    if (!has_size || desc.mip_count == 0 || desc.mip_count > gpu::full_mip_count(extent)) {
        return std::nullopt;
    }
    std::uint64_t size = 0;
    for (std::uint32_t mip = 0; mip < desc.mip_count; ++mip) {
        size += gpu::image_size(to_gpu(desc.format, desc.content), gpu::mip_extent(extent, mip));
    }
    return size;
}

} // namespace bytee::render::detail
