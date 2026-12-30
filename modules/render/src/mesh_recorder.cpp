#include "mesh_recorder.hpp"

#include "gpu_types.hpp"

#include <cstddef>
#include <optional>

namespace bytee::render::detail {

namespace {

bool share_buffers(const MeshGeometry& a, const MeshGeometry& b) noexcept {
    return a.page == b.page && a.vertices.has_value() == b.vertices.has_value();
}

} // namespace

void record_meshes(gpu::CommandList& commands, const MeshCommands& meshes, std::uint32_t shadow_map) {
    std::optional<MeshVariant> bound_variant;
    const MeshGeometry* bound_buffers = nullptr;
    for (const MeshDraw& draw : meshes.draws) {
        const MeshGeometry& geometry = draw.geometry;
        if (bound_variant != draw.variant) {
            bound_variant = draw.variant;
            commands.bind_pipeline(meshes.pipelines[static_cast<std::size_t>(draw.variant)]);
        }
        if (bound_buffers == nullptr || !share_buffers(*bound_buffers, geometry)) {
            bound_buffers = &geometry;
            const VertexSource vertices = geometry.vertices.value_or(meshes.skinned_vertices);
            commands.bind_index_buffer(geometry.indices, 0, gpu::IndexType::Uint32);
            commands.push_constants(GpuDraw{.view = meshes.view,
                                            .positions = vertices.positions,
                                            .attributes = vertices.attributes,
                                            .shadow_map = shadow_map});
        }
        commands.draw_indexed(geometry.index_count, draw.instance_count, geometry.first_index,
                              static_cast<std::int32_t>(geometry.first_vertex), draw.first_instance);
    }
}

} // namespace bytee::render::detail
