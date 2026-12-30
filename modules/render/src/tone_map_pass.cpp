#include "tone_map_pass.hpp"

#include <cstdint>

namespace bytee::render::detail {

namespace {

struct PushConstants { // shaders/tone_map.frag
    std::uint32_t source = 0;
    std::uint32_t sample_count = 1;
    float exposure = 1.0f;
    std::uint32_t encode_srgb = 0;
};

} // namespace

void ToneMapPass::setup(gpu::graph::PassBuilder& builder) {
    builder.read(source, gpu::ResourceState::ShaderRead);
    target_encodes_ = gpu::is_srgb_format(builder.desc(target).format);
    builder.color_attachment({.texture = target, .load = gpu::LoadOp::DontCare});
}

void ToneMapPass::execute(gpu::graph::PassContext& context) {
    context.commands().bind_pipeline(pipeline);
    context.commands().push_constants(PushConstants{.source = gpu::bindless_index(context.texture(source)),
                                                    .sample_count = context.desc(source).sample_count,
                                                    .exposure = exposure,
                                                    .encode_srgb = target_encodes_ ? 0u : 1u});
    context.commands().draw(3);
}

} // namespace bytee::render::detail
