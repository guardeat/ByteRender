#include "bloom.hpp"

#include <bytee/math/vec.hpp>

#include <algorithm>

namespace bytee::render::detail {

namespace {

constexpr float k_spread = 0.6f; // how much of each size is the next smaller one: the larger, the wider

struct PushConstants { // shaders/bloom.glsl
    math::Vec2 pixel;
    math::Vec2 texel;
    std::uint32_t coarse = 0;
    std::uint32_t fine = 0;
    std::uint32_t bilinear = 0;
    float amount = 0.0f;
    std::uint32_t calms = 0;
};

math::Vec2 size_of_pixel(const core::Extent3D& extent) noexcept {
    return {1.0f / static_cast<float>(extent.width), 1.0f / static_cast<float>(extent.height)};
}

} // namespace

void BloomPass::setup(gpu::graph::PassBuilder& builder) {
    builder.read(coarse);
    if (fine) {
        builder.read(*fine);
    }
    output_ = builder.create_texture("bloom", {.extent = extent, .format = k_light_format});
    builder.color_attachment({.texture = output_, .load = gpu::LoadOp::DontCare});
}

void BloomPass::execute(gpu::graph::PassContext& context) {
    context.commands().bind_pipeline(pipeline);
    context.commands().push_constants(PushConstants{.pixel = size_of_pixel(extent),
                                                    .texel = size_of_pixel(context.desc(coarse).extent),
                                                    .coarse = gpu::bindless_index(context.texture(coarse)),
                                                    .fine = fine ? gpu::bindless_index(context.texture(*fine)) : 0,
                                                    .bilinear = gpu::bindless_index(sampler),
                                                    .amount = amount,
                                                    .calms = calms ? 1u : 0u});
    context.commands().draw(3);
}

gpu::graph::TextureRef Bloom::add_passes(gpu::graph::RenderGraph& graph, const SceneImage& scene) {
    // As many sizes as there are down to a few pixels: the glow is as wide in a large picture as in a small one.
    core::Extent3D extent{.width = scene.extent.width, .height = scene.extent.height};
    gpu::graph::TextureRef light = scene.light;
    std::uint32_t levels = 0;
    while (levels < k_max_levels && (levels == 0 || std::min(extent.width, extent.height) >= 8)) {
        BloomPass& pass = down_[levels];
        extent.width = std::max(extent.width / 2, 1u);
        extent.height = std::max(extent.height / 2, 1u);
        pass.coarse = light;
        pass.extent = extent;
        pass.pipeline = down_pipeline;
        pass.sampler = sampler;
        pass.calms = levels == 0;
        graph.add_pass("bloom down", pass);
        light = pass.output();
        ++levels;
    }
    for (std::uint32_t level = levels; level-- > 0;) {
        BloomPass& pass = up_[level];
        pass.coarse = light;
        pass.fine = level == 0 ? scene.light : down_[level - 1].output();
        pass.extent = graph.texture(*pass.fine).desc.extent;
        pass.pipeline = up_pipeline;
        pass.sampler = sampler;
        pass.amount = level == 0 ? strength : k_spread;
        graph.add_pass("bloom up", pass);
        light = pass.output();
    }
    return light;
}

} // namespace bytee::render::detail
