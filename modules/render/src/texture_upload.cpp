#include "texture_upload.hpp"

#include <bytee/gpu/format.hpp>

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

} // namespace

core::Result<gpu::Texture> upload_texture(gpu::Device& device, const TextureDesc& desc) {
    BYTEE_TRY(validate(desc));
    const core::Extent3D extent{.width = desc.width, .height = desc.height};
    core::Result<gpu::Texture> texture = device.create_texture(
        {.extent = extent,
         .mip_levels = gpu::full_mip_count(extent),
         .format = desc.content == TextureContent::Color ? gpu::Format::RGBA8Srgb : gpu::Format::RGBA8Unorm,
         .usage = gpu::TextureUsage::Sampled | gpu::TextureUsage::CopyDst | gpu::TextureUsage::CopySrc,
         .debug_name = desc.debug_name});
    if (!texture) {
        return texture;
    }
    BYTEE_TRY(device.upload(*texture, desc.pixels, {.after = gpu::ResourceState::CopyDst}));
    BYTEE_TRY(make_mips(device, *texture));
    return texture;
}

} // namespace bytee::render::detail
