#include "scene_pass.hpp"

#include "gpu_types.hpp"

#include <cstddef>
#include <optional>

namespace bytee::render::detail {

void ScenePass::setup(gpu::graph::PassBuilder& builder) {
    if (skinned_buffer) {
        builder.read(*skinned_buffer, gpu::ResourceState::ShaderRead);
    }
    light_ = builder.create_texture("scene light",
                                    {.extent = extent, .sample_count = sample_count, .format = k_light_format});
    const gpu::graph::TextureRef depth = builder.create_texture(
        "scene depth", {.extent = extent, .sample_count = sample_count, .format = k_depth_format});
    builder.color_attachment(
        {.texture = light_, .clear = {.r = background.x, .g = background.y, .b = background.z, .a = 1.0f}});
    builder.depth_attachment({.texture = depth, .store = gpu::StoreOp::DontCare});
}

namespace {

bool share_buffers(const MeshGeometry& a, const MeshGeometry& b) noexcept {
    return a.page == b.page && a.vertices.has_value() == b.vertices.has_value();
}

} // namespace

void ScenePass::execute(gpu::graph::PassContext& context) {
    gpu::CommandList& commands = context.commands();
    std::optional<MeshVariant> bound_variant;
    const MeshGeometry* bound_buffers = nullptr;
    for (const MeshDraw& draw : draws) {
        const MeshGeometry& geometry = draw.geometry;
        if (bound_variant != draw.variant) {
            bound_variant = draw.variant;
            commands.bind_pipeline(pipelines[static_cast<std::size_t>(draw.variant)]);
            bound_buffers = nullptr; // push constants belong to a pipeline
        }
        if (bound_buffers == nullptr || !share_buffers(*bound_buffers, geometry)) {
            bound_buffers = &geometry;
            const VertexSource vertices = geometry.vertices.value_or(skinned_vertices);
            commands.bind_index_buffer(geometry.indices, 0, gpu::IndexType::Uint32);
            commands.push_constants(
                GpuDraw{.view = view, .positions = vertices.positions, .attributes = vertices.attributes});
        }
        commands.draw_indexed(geometry.index_count, draw.instance_count, geometry.first_index,
                              static_cast<std::int32_t>(geometry.first_vertex), draw.first_instance);
    }
}

} // namespace bytee::render::detail
