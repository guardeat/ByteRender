#include "gltf_image.hpp"

#define STBI_NO_STDIO
#include <limits>
#include <memory>
#include <stb_image.h>

namespace bytee::render::gltf::detail {

core::Result<Image> decode_image(std::span<const std::byte> file) {
    if (file.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        return core::make_error(core::ErrorCode::InvalidArgument, "glTF: an image of more than 2 GB");
    }
    constexpr int k_channels = 4;
    int width = 0;
    int height = 0;
    int channels_in_file = 0;
    const std::unique_ptr<stbi_uc, void (*)(void*)> pixels{
        stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(file.data()), static_cast<int>(file.size()), &width,
                              &height, &channels_in_file, k_channels),
        stbi_image_free};
    if (!pixels) {
        return core::make_error(core::ErrorCode::InvalidArgument, "glTF: an image that is no PNG or JPEG: {}",
                                stbi_failure_reason());
    }
    const auto* bytes = reinterpret_cast<const std::byte*>(pixels.get());
    const std::size_t size = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * k_channels;
    return Image{.width = static_cast<std::uint32_t>(width),
                 .height = static_cast<std::uint32_t>(height),
                 .pixels = {bytes, bytes + size}};
}

} // namespace bytee::render::gltf::detail
