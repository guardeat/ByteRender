#include "mesh_upload.hpp"

#include "gpu_types.hpp"

#include <span>
#include <utility>

namespace bytee::render::detail {

core::Result<void> upload_geometry(gpu::Device& device, const GeometryStore::Page& page, const GeometryRange& range,
                                   const PackedMesh& mesh) {
    BYTEE_TRY(device.upload(page.positions, std::uint64_t{range.vertices.first} * sizeof(math::Vec3),
                            std::as_bytes(std::span{mesh.vertices.positions})));
    BYTEE_TRY(device.upload(page.attributes, std::uint64_t{range.vertices.first} * sizeof(GpuVertexAttributes),
                            std::as_bytes(std::span{mesh.vertices.attributes})));
    BYTEE_TRY(device.upload(page.indices, std::uint64_t{range.indices.first} * sizeof(std::uint32_t),
                            std::as_bytes(std::span{mesh.indices})));
    return {};
}

core::Result<MeshSkin> upload_skin(gpu::Device& device, const PackedSkin& skin) {
    core::Result<gpu::Buffer> buffer = device.create_buffer(
        {.size = skin.vertices.size() * sizeof(GpuSkinVertex),
         .usage = gpu::BufferUsage::Storage | gpu::BufferUsage::CopyDst | gpu::BufferUsage::CopySrc,
         .debug_name = "mesh skin"});
    if (!buffer) {
        return std::move(buffer).error();
    }
    BYTEE_TRY(device.upload(*buffer, 0, std::as_bytes(std::span{skin.vertices})));
    const std::uint64_t address = device.info(*buffer).device_address;
    return MeshSkin{.vertices = std::move(*buffer), .address = address, .joint_bounds = skin.joint_bounds};
}

} // namespace bytee::render::detail
