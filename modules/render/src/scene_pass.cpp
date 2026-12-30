#include "scene_pass.hpp"

#include "gpu_types.hpp"

#include <cstddef>
#include <optional>

namespace bytee::render::detail {

void ScenePass::setup(gpu::graph::PassBuilder& builder) {
    light_ = builder.create_texture("scene light", {.extent = extent, .format = k_light_format});
    const gpu::graph::TextureRef depth =
        builder.create_texture("scene depth", {.extent = extent, .format = k_depth_format});
    builder.color_attachment(
        {.texture = light_, .clear = {.r = background.x, .g = background.y, .b = background.z, .a = 1.0f}});
    builder.depth_attachment({.texture = depth, .store = gpu::StoreOp::DontCare});
}

void ScenePass::execute(gpu::graph::PassContext& context) {
    gpu::CommandList& commands = context.commands();
    std::optional<MeshVariant> bound_variant;
    std::optional<std::uint32_t> bound_page;
    for (const MeshDraw& draw : draws) {
        const MeshGeometry& geometry = draw.geometry;
        if (bound_variant != draw.variant) {
            bound_variant = draw.variant;
            commands.bind_pipeline(pipelines[static_cast<std::size_t>(draw.variant)]);
            bound_page.reset(); // push constants belong to a pipeline
        }
        if (bound_page != geometry.page) {
            bound_page = geometry.page;
            commands.bind_index_buffer(geometry.indices, 0, gpu::IndexType::Uint32);
            commands.push_constants(
                GpuDraw{.view = view, .positions = geometry.positions, .attributes = geometry.attributes});
        }
        commands.draw_indexed(geometry.index_count, draw.instance_count, geometry.first_index,
                              static_cast<std::int32_t>(geometry.first_vertex), draw.first_instance);
    }
}

} // namespace bytee::render::detail
