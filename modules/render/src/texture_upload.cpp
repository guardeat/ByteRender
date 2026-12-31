#include "texture_upload.hpp"

#include <bytee/gpu/cube.hpp>
#include <bytee/gpu/format.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

namespace bytee::render::detail {

namespace {

core::Result<void> validate(const TextureDesc& desc) {
    const std::uint64_t expected = std::uint64_t{desc.width} * desc.height * 4;
    if (expected == 0 || desc.pixels.size() != expected) {
        return core::make_error(core::ErrorCode::InvalidArgument, "texture '{}': {} bytes are not {} x {} RGBA pixels",
                                desc.debug_name, desc.pixels.size(), desc.width, desc.height);
    }
    return {};
}

core::Result<void> make_mips(gpu::Device& device, gpu::TextureHandle texture) {
    core::Result<gpu::CommandList> commands = device.begin_commands();
    if (!commands) {
        return std::move(commands).error();
    }
    commands->generate_mips(texture);
    const gpu::TextureBarrier to_read{
        .texture = texture, .before = gpu::ResourceState::CopyDst, .after = gpu::ResourceState::ShaderRead};
    commands->barrier({}, std::span{&to_read, 1});
    BYTEE_TRY(device.submit(std::move(*commands)));
    return {};
}

// `pixels`: of the first mip, layer after layer. `desc`: all but how it is used.
core::Result<gpu::Texture> create_with_mips(gpu::Device& device, gpu::TextureDesc desc,
                                            std::span<const std::byte> pixels) {
    desc.usage = gpu::TextureUsage::Sampled | gpu::TextureUsage::CopyDst | gpu::TextureUsage::CopySrc;
    core::Result<gpu::Texture> texture = device.create_texture(desc);
    if (!texture) {
        return texture;
    }
    BYTEE_TRY(device.upload(
        *texture, pixels, {.region = {.array_layer_count = desc.array_layers}, .after = gpu::ResourceState::CopyDst}));
    BYTEE_TRY(make_mips(device, *texture));
    return texture;
}

} // namespace

core::Result<gpu::Texture> upload_texture(gpu::Device& device, const TextureDesc& desc) {
    BYTEE_TRY(validate(desc));
    const core::Extent3D extent{.width = desc.width, .height = desc.height};
    return create_with_mips(
        device,
        {.extent = extent,
         .mip_levels = gpu::full_mip_count(extent),
         .format = desc.content == TextureContent::Color ? gpu::Format::RGBA8Srgb : gpu::Format::RGBA8Unorm,
         .debug_name = desc.debug_name},
        desc.pixels);
}

core::Result<void> validate(const SkyTextureDesc& desc) {
    const std::uint64_t expected = std::uint64_t{desc.width} * desc.height;
    if (expected == 0 || desc.pixels.size() != expected) {
        return core::make_error(core::ErrorCode::InvalidArgument, "sky texture '{}': {} colors are not {} x {} pixels",
                                desc.debug_name, desc.pixels.size(), desc.width, desc.height);
    }
    return {};
}

core::Result<gpu::Texture> upload_texture(gpu::Device& device, const SkyCube& cube, std::string_view name) {
    const std::uint64_t expected = std::uint64_t{cube.size} * cube.size * gpu::k_cube_face_count;
    if (expected == 0 || cube.pixels.size() != expected) {
        return core::make_error(core::ErrorCode::InvalidArgument, "sky texture '{}': its faces are incomplete", name);
    }
    const core::Extent3D extent{.width = cube.size, .height = cube.size};
    return create_with_mips(device,
                            {.dimension = gpu::TextureDimension::TextureCube,
                             .extent = extent,
                             .mip_levels = gpu::full_mip_count(extent),
                             .array_layers = gpu::k_cube_face_count,
                             .format = gpu::Format::RGBA16Float,
                             .debug_name = name},
                            std::as_bytes(std::span{cube.pixels}));
}

} // namespace bytee::render::detail
