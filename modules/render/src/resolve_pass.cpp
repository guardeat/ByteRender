#include "resolve_pass.hpp"

#include <bytee/render/effect.hpp>

#include <cstdint>

namespace bytee::render::detail {

namespace {

struct PushConstants { // shaders/resolve.frag
    std::uint32_t light = 0;
    std::uint32_t depth = 0;
    std::uint32_t sample_count = 1;
    float exposure = 1.0f;
    float z_near = 0.0f;
};

} // namespace

void ResolvePass::setup(gpu::graph::PassBuilder& builder) {
    builder.read(source_light, gpu::ResourceState::ShaderRead);
    builder.read(source_depth, gpu::ResourceState::ShaderRead);
    const core::Extent3D extent = builder.desc(source_light).extent;
    light_ = builder.create_texture("light", {.extent = extent, .format = k_light_format});
    distance_ = builder.create_texture("distance", {.extent = extent, .format = k_distance_format});
    builder.color_attachment({.texture = light_, .load = gpu::LoadOp::DontCare});
    builder.color_attachment({.texture = distance_, .load = gpu::LoadOp::DontCare});
}

void ResolvePass::execute(gpu::graph::PassContext& context) {
    context.commands().bind_pipeline(pipeline);
    context.commands().push_constants(PushConstants{.light = gpu::bindless_index(context.texture(source_light)),
                                                    .depth = gpu::bindless_index(context.texture(source_depth)),
                                                    .sample_count = context.desc(source_light).sample_count,
                                                    .exposure = exposure,
                                                    .z_near = z_near});
    context.commands().draw(3);
}

} // namespace bytee::render::detail
