#pragma once

#include <bytee/core/result.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace bytee::render::gltf::detail {

struct Image {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<std::byte> pixels; // RGBA, 8 bits each
};

[[nodiscard]] core::Result<Image> decode_image(std::span<const std::byte> file); // PNG or JPEG

} // namespace bytee::render::gltf::detail
