#include "texture_upload.hpp"

#include "texture_format.hpp"

#include <bytee/gpu/cube.hpp>
#include <bytee/gpu/format.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

namespace bytee::render::detail {

namespace {

// CopySrc: captures read them back.
constexpr core::Flags<gpu::TextureUsage> k_usage =
    gpu::TextureUsage::Sampled | gpu::TextureUsage::CopyDst | gpu::TextureUsage::CopySrc;

core::Result<void> validate(const TextureDesc& desc) {
    if (desc.format == TextureFormat::Bc5 && desc.content == TextureContent::Color) {
        return core::make_error(core::ErrorCode::InvalidArgument, "texture '{}': BC5 has no colors", desc.debug_name);
    }
    const std::optional<std::uint64_t> expected = pixels_size(desc);
    if (!expected) {
        return core::make_error(core::ErrorCode::InvalidArgument, "texture '{}': {} x {} pixels cannot have {} mips",
                                desc.debug_name, desc.width, desc.height, desc.mip_count);
    }
    if (desc.pixels.size() != *expected) {
        return core::make_error(core::ErrorCode::InvalidArgument,
                                "texture '{}': {} bytes given, {} x {} pixels with {} mips of this format need {}",
                                desc.debug_name, desc.pixels.size(), desc.width, desc.height, desc.mip_count,
                                *expected);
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
    desc.usage = k_usage;
    core::Result<gpu::Texture> texture = device.create_texture(desc);
    if (!texture) {
        return texture;
    }
    BYTEE_TRY(device.upload(
        *texture, pixels, {.region = {.array_layer_count = desc.array_layers}, .after = gpu::ResourceState::CopyDst}));
    BYTEE_TRY(make_mips(device, *texture));
    return texture;
}

// `pixels`: of every mip, the largest first. `desc`: all but how it is used.
core::Result<gpu::Texture> create_from_mips(gpu::Device& device, gpu::TextureDesc desc,
                                            std::span<const std::byte> pixels) {
    desc.usage = k_usage;
    core::Result<gpu::Texture> texture = device.create_texture(desc);
    if (!texture) {
        return texture;
    }
    const core::Result<gpu::Buffer> source = device.create_buffer({.size = pixels.size(),
                                                                   .usage = gpu::BufferUsage::CopySrc,
                                                                   .memory = gpu::MemoryLocation::Upload,
                                                                   .debug_name = "texture upload"});
    if (!source) {
        return source.error();
    }
    BYTEE_TRY(device.write(*source, 0, pixels));
    core::Result<gpu::CommandList> commands = device.begin_commands();
    if (!commands) {
        return std::move(commands).error();
    }
    const auto change = [&](gpu::ResourceState before, gpu::ResourceState after) {
        const gpu::TextureBarrier barrier{.texture = *texture, .before = before, .after = after};
        commands->barrier({}, std::span{&barrier, 1});
    };
    change(gpu::ResourceState::Undefined, gpu::ResourceState::CopyDst);
    std::uint64_t offset = 0;
    for (std::uint32_t mip = 0; mip < desc.mip_levels; ++mip) {
        commands->copy_buffer_to_texture(*source, offset, *texture, {.mip_level = mip});
        offset += gpu::image_size(desc.format, gpu::mip_extent(desc.extent, mip));
    }
    change(gpu::ResourceState::CopyDst, gpu::ResourceState::ShaderRead);
    BYTEE_TRY(device.submit(std::move(*commands)));
    return texture;
}

} // namespace

core::Result<gpu::Texture> upload_texture(gpu::Device& device, const TextureDesc& desc) {
    BYTEE_TRY(validate(desc));
    gpu::TextureDesc texture{.extent = {.width = desc.width, .height = desc.height},
                             .mip_levels = desc.mip_count,
                             .format = to_gpu(desc.format, desc.content),
                             .debug_name = desc.debug_name};
    if (desc.format == TextureFormat::Rgba8 && desc.mip_count == 1) {
        texture.mip_levels = gpu::full_mip_count(texture.extent);
        return create_with_mips(device, texture, desc.pixels);
    }
    return create_from_mips(device, texture, desc.pixels);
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
