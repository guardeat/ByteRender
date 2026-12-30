#pragma once

#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>
#include <bytee/render/texture.hpp>

namespace bytee::render::detail {

// Checks the description, uploads the pixels and has the GPU make the mips.
[[nodiscard]] core::Result<gpu::Texture> upload_texture(gpu::Device& device, const TextureDesc& desc);

} // namespace bytee::render::detail
