#include "read_back.hpp"

#include "asset_store.hpp"
#include "texture_format.hpp"

#include <bytee/gpu/cube.hpp>
#include <bytee/render/detail/keep.hpp>

#include <span>

namespace bytee::render::detail {

namespace {

template <class Value_>
core::Result<std::vector<Value_>> read_buffer(gpu::Device& device, gpu::BufferHandle source, Range range) {
    std::vector<Value_> values(range.count);
    const std::uint64_t size = values.size() * sizeof(Value_);
    const core::Result<gpu::Buffer> copy = device.create_buffer({.size = size,
                                                                 .usage = gpu::BufferUsage::CopyDst,
                                                                 .memory = gpu::MemoryLocation::Readback,
                                                                 .debug_name = "read back"});
    if (!copy) {
        return copy.error();
    }
    core::Result<gpu::CommandList> commands = device.begin_commands();
    if (!commands) {
        return std::move(commands).error();
    }
    const gpu::BufferBarrier before{
        .buffer = source, .before = gpu::ResourceState::CopyDst, .after = gpu::ResourceState::CopySrc};
    commands->barrier(std::span{&before, 1}, {});
    commands->copy_buffer(source, std::uint64_t{range.first} * sizeof(Value_), *copy, 0, size);
    const gpu::BufferBarrier after{
        .buffer = *copy, .before = gpu::ResourceState::CopyDst, .after = gpu::ResourceState::HostRead};
    commands->barrier(std::span{&after, 1}, {});
    const core::Result<gpu::SyncPoint> done = device.submit(std::move(*commands));
    if (!done) {
        return done.error();
    }
    BYTEE_TRY(device.wait(*done));
    BYTEE_TRY(device.read(*copy, 0, std::as_writable_bytes(std::span{values})));
    return values;
}

constexpr gpu::ResourceState k_texture_state = gpu::ResourceState::ShaderRead; // of all loaded textures

} // namespace

core::Result<PackedMesh> read_back(gpu::Device& device, const GeometryStore& geometry, const Mesh& mesh) {
    const GeometryStore::Page& page = geometry.page(mesh.geometry.page);
    const Range vertices = mesh.geometry.vertices;
    PackedMesh packed{.bounds = mesh.bounds};
    BYTEE_TRY(keep(packed.vertices.positions, read_buffer<math::Vec3>(device, page.positions, vertices)));
    BYTEE_TRY(keep(packed.vertices.attributes, read_buffer<GpuVertexAttributes>(device, page.attributes, vertices)));
    BYTEE_TRY(keep(packed.indices, read_buffer<std::uint32_t>(device, page.indices, mesh.geometry.indices)));
    if (mesh.skin) {
        packed.skin = PackedSkin{.joint_bounds = mesh.skin->joint_bounds};
        BYTEE_TRY(keep(packed.skin->vertices,
                       read_buffer<GpuSkinVertex>(device, mesh.skin->vertices, {.first = 0, .count = vertices.count})));
    }
    return packed;
}

core::Result<TexturePixels> read_back_texture(gpu::Device& device, gpu::TextureHandle texture) {
    const gpu::TextureInfo& info = device.info(texture);
    const FormatAndContent is = from_gpu(info.format);
    TexturePixels result{.width = info.extent.width,
                         .height = info.extent.height,
                         .content = is.content,
                         .format = is.format,
                         .mip_count = info.mip_levels};
    for (std::uint32_t mip = 0; mip < info.mip_levels; ++mip) {
        const std::size_t offset = result.pixels.size();
        result.pixels.resize(offset + gpu::image_size(info.format, gpu::mip_extent(info.extent, mip)));
        BYTEE_TRY(device.download(texture, std::span{result.pixels}.subspan(offset),
                                  {.region = {.mip_level = mip}, .before = k_texture_state, .after = k_texture_state}));
    }
    return result;
}

core::Result<SkyCube> read_back_sky(gpu::Device& device, gpu::TextureHandle texture) {
    SkyCube cube{.size = device.info(texture).extent.width};
    cube.pixels.resize(std::size_t{cube.size} * cube.size * gpu::k_cube_face_count);
    BYTEE_TRY(device.download(texture, std::as_writable_bytes(std::span{cube.pixels}),
                              {.region = {.array_layer_count = gpu::k_cube_face_count},
                               .before = k_texture_state,
                               .after = k_texture_state}));
    return cube;
}

} // namespace bytee::render::detail
