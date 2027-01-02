#pragma once

#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>

namespace bytee::render::detail {

// Stand in for textures a material does not have.
struct DefaultTextures {
    gpu::Texture white;
    gpu::Texture flat_normal;
};

[[nodiscard]] core::Result<DefaultTextures> create_default_textures(gpu::Device& device);

} // namespace bytee::render::detail
