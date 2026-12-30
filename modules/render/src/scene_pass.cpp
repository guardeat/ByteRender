#include "scene_pass.hpp"

#include "gpu_types.hpp"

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
    commands.bind_pipeline(pipeline);
    gpu::BufferHandle bound;
    for (const MeshDraw& draw : draws) {
        if (draw.indices != bound) { // another page
            bound = draw.indices;
            commands.bind_index_buffer(draw.indices, 0, gpu::IndexType::Uint32);
            commands.push_constants(GpuDraw{.view = view, .positions = draw.positions, .attributes = draw.attributes});
        }
        commands.draw_indexed(draw.index_count, draw.instance_count, draw.first_index,
                              static_cast<std::int32_t>(draw.first_vertex), draw.first_instance);
    }
}

} // namespace bytee::render::detail
