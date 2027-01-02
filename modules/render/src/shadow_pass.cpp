#include "shadow_pass.hpp"

#include "cascades.hpp"

namespace bytee::render::detail {

void ShadowPass::setup(gpu::graph::PassBuilder& builder) {
    if (skinned_buffer) {
        builder.read(*skinned_buffer, gpu::ResourceState::ShaderRead);
    }
    map_ = shared_map ? *shared_map
                      : builder.create_texture("sun shadows", {.extent = {.width = resolution, .height = resolution},
                                                               .array_layers = k_cascade_count,
                                                               .format = k_shadow_format});
    builder.depth_attachment({.texture = map_, .array_layer = cascade});
}

void ShadowPass::execute(gpu::graph::PassContext& context) {
    record_meshes(context.commands(), casters);
}

} // namespace bytee::render::detail
