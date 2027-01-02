#pragma once

#include "geometry_store.hpp"
#include "packed_mesh.hpp"
#include "sky_cube.hpp"

#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>
#include <bytee/render/texture.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace bytee::render::detail {

struct Mesh;

struct TexturePixels { // see TextureDesc
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    TextureContent content = TextureContent::Color;
    TextureFormat format = TextureFormat::Rgba8;
    std::uint32_t mip_count = 1;
    std::vector<std::byte> pixels;
};

// Assets as they were given to the GPU. They wait for it: for tools.
[[nodiscard]] core::Result<PackedMesh> read_back(gpu::Device& device, const GeometryStore& geometry, const Mesh& mesh);
[[nodiscard]] core::Result<TexturePixels> read_back_texture(gpu::Device& device, gpu::TextureHandle texture);
[[nodiscard]] core::Result<SkyCube> read_back_sky(gpu::Device& device, gpu::TextureHandle texture);

} // namespace bytee::render::detail
