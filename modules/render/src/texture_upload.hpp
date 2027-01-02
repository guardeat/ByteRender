#pragma once

#include "sky_cube.hpp"

#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>
#include <bytee/render/sky.hpp>
#include <bytee/render/texture.hpp>

#include <string_view>

namespace bytee::render::detail {

// Checks the description, uploads the pixels and has the GPU make the mips that are not among them.
[[nodiscard]] core::Result<gpu::Texture> upload_texture(gpu::Device& device, const TextureDesc& desc);
[[nodiscard]] core::Result<gpu::Texture> upload_texture(gpu::Device& device, const SkyCube& cube,
                                                        std::string_view name);

[[nodiscard]] core::Result<void> validate(const SkyTextureDesc& desc);

} // namespace bytee::render::detail
