#include "mesh_recorder.hpp"

#include "gpu_types.hpp"

#include <optional>

namespace bytee::render::detail {

namespace {

bool share_buffers(const MeshGeometry& a, const MeshGeometry& b) noexcept {
    return a.page == b.page && a.vertices.has_value() == b.vertices.has_value();
}

} // namespace

void record_meshes(gpu::CommandList& commands, const MeshCommands& meshes, const ShadowMaps& shadow_maps) {
    std::optional<MeshVariant> bound_variant;
    const MeshGeometry* bound_buffers = nullptr;
    for (const MeshDraw& draw : meshes.draws) {
        const MeshGeometry& geometry = draw.geometry;
        const bool new_pipeline = bound_variant != draw.variant;
        const bool new_buffers = bound_buffers == nullptr || !share_buffers(*bound_buffers, geometry);
        if (new_pipeline) {
            bound_variant = draw.variant;
            commands.bind_pipeline(meshes.pipelines[draw.variant.index()]);
        }
        if (new_buffers) {
            bound_buffers = &geometry;
            commands.bind_index_buffer(geometry.indices, 0, gpu::IndexType::Uint32);
        }
        if (new_buffers || new_pipeline) {
            // Vulkan keeps constants from one pipeline to the next, but Mesa's lavapipe loses them for the fragment
            // shader when the pipeline before had none: opaque shadows, then masked ones.
            const VertexSource vertices = geometry.vertices.value_or(meshes.skinned_vertices);
            commands.push_constants(GpuDraw{.view = meshes.view,
                                            .positions = vertices.positions,
                                            .attributes = vertices.attributes,
                                            .shadow_map = shadow_maps.sun,
                                            .light_shadow_map = shadow_maps.lights});
        }
        commands.draw_indexed(geometry.index_count, draw.instance_count, geometry.first_index,
                              static_cast<std::int32_t>(geometry.first_vertex), draw.first_instance);
    }
}

} // namespace bytee::render::detail
