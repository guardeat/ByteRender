#include "shadow_pass.hpp"

#include <bytee/render/detail/keep.hpp>

namespace bytee::render::detail {

core::Result<gpu::graph::TextureRef> ShadowPass::add_to_graph(const PictureContext& context,
                                                              const ShadowMapDesc& desc) {
    desc_ = desc;
    casters_ = {};
    if (desc.volume) {
        BYTEE_TRY(keep(casters_, find_casters(context)));
    }
    skinned_buffer_ = context.skinned_buffer;
    context.graph.add_pass(desc.name, *this);
    return map_;
}

core::Result<MeshCommands> ShadowPass::find_casters(const PictureContext& context) const {
    const DrawList& casters = context.scene.draw_lists()[*desc_.volume];
    std::uint64_t view = 0;
    BYTEE_TRY(
        keep(view, context.buffers.write_view(context.device, *desc_.volume,
                                              {.view_projection = desc_.world_to_shadow,
                                               .instance_lists = context.addresses.instance_lists,
                                               .materials = context.addresses.materials,
                                               .camera_position = desc_.camera_position,
                                               .material_sampler = gpu::bindless_index(context.fixed.samplers.material),
                                               .time = context.frame.time},
                                              casters)));
    return context.mesh_commands(casters.solid_draws(), desc_.pipelines, view);
}

void ShadowPass::setup(gpu::graph::PassBuilder& builder) {
    if (skinned_buffer_) {
        builder.read(*skinned_buffer_, gpu::ResourceState::ShaderRead);
    }
    map_ = desc_.shared_map
               ? *desc_.shared_map
               : builder.create_texture(desc_.name, {.extent = {.width = desc_.resolution, .height = desc_.resolution},
                                                     .array_layers = desc_.layer_count,
                                                     .format = k_shadow_format});
    builder.depth_attachment({.texture = map_, .array_layer = desc_.layer});
}

void ShadowPass::execute(gpu::graph::PassContext& context) {
    record_meshes(context.commands(), casters_);
}

} // namespace bytee::render::detail
