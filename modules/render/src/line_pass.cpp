#include "line_pass.hpp"

namespace bytee::render::detail {

namespace {

struct PushConstants { // shaders/lines.vert
    math::Mat4 view_projection;
    std::uint64_t vertices = 0;
    std::uint32_t encode_srgb = 0;
    std::uint32_t padding = 0;
};

} // namespace

void LinePass::setup(gpu::graph::PassBuilder& builder) {
    target_encodes_ = gpu::is_srgb_format(builder.desc(target).format);
    builder.color_attachment({.texture = target, .load = gpu::LoadOp::Load});
}

void LinePass::execute(gpu::graph::PassContext& context) {
    context.commands().bind_pipeline(pipeline);
    context.commands().push_constants(PushConstants{
        .view_projection = view_projection, .vertices = vertices, .encode_srgb = target_encodes_ ? 0u : 1u});
    context.commands().draw(vertex_count);
}

} // namespace bytee::render::detail
