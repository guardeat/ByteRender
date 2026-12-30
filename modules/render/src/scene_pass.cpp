#include "scene_pass.hpp"

namespace bytee::render::detail {

void ScenePass::setup(gpu::graph::PassBuilder& builder) {
    builder.read(sky_light, gpu::ResourceState::ShaderRead);
    if (skinned_buffer) {
        builder.read(*skinned_buffer, gpu::ResourceState::ShaderRead);
    }
    if (shadow_map) {
        builder.read(*shadow_map, gpu::ResourceState::ShaderRead);
    }
    light_ = builder.create_texture("scene light",
                                    {.extent = extent, .sample_count = sample_count, .format = k_light_format});
    const gpu::graph::TextureRef depth = builder.create_texture(
        "scene depth", {.extent = extent, .sample_count = sample_count, .format = k_depth_format});
    builder.color_attachment(
        {.texture = light_, .clear = {.r = background.x, .g = background.y, .b = background.z, .a = 1.0f}});
    builder.depth_attachment({.texture = depth, .store = gpu::StoreOp::DontCare});
}

void ScenePass::execute(gpu::graph::PassContext& context) {
    record_meshes(context.commands(), meshes, shadow_map ? gpu::bindless_index(context.texture(*shadow_map)) : 0);
    if (sky) { // last: most of it is hidden
        context.commands().bind_pipeline(sky->pipeline);
        context.commands().push_constants(sky->draw);
        context.commands().draw(3);
    }
}

} // namespace bytee::render::detail
