#include "ambient_occlusion.hpp"

#include "fullscreen.hpp"

#include <bytee/math/scalar.hpp>

#include <cmath>

namespace bytee::render::detail {

namespace {

struct PushConstants { // shaders/ambient_occlusion.glsl
    math::Vec2 picture_size;
    math::Vec2 view_size;
    float radius = 0.0f;
    float strength = 0.0f;
    std::uint32_t light = 0;
    std::uint32_t distance = 0;
    std::uint32_t visibility = 0;
};

PushConstants to_gpu(const OcclusionSettings& settings, const gpu::graph::PassContext& context,
                     gpu::graph::TextureRef distance) {
    const core::Extent3D extent = context.desc(distance).extent;
    return {.picture_size = {static_cast<float>(extent.width), static_cast<float>(extent.height)},
            .view_size = settings.view_size,
            .radius = settings.radius,
            .strength = settings.strength,
            .distance = gpu::bindless_index(context.texture(distance))};
}

} // namespace

void VisibilityPass::setup(gpu::graph::PassBuilder& builder) {
    builder.read(distance);
    const core::Extent3D extent = builder.desc(distance).extent;
    output_ = builder.create_texture("visibility",
                                     {.extent = {.width = (extent.width + 1) / 2, .height = (extent.height + 1) / 2},
                                      .format = k_visibility_format});
    builder.color_attachment({.texture = output_, .load = gpu::LoadOp::DontCare});
}

void VisibilityPass::execute(gpu::graph::PassContext& context) {
    draw_fullscreen(context.commands(), pipeline, to_gpu(settings, context, distance));
}

void OcclusionPass::setup(gpu::graph::PassBuilder& builder) {
    builder.read(light);
    builder.read(distance);
    builder.read(visibility);
    output_ =
        builder.create_texture("occluded light", {.extent = builder.desc(light).extent, .format = k_light_format});
    builder.color_attachment({.texture = output_, .load = gpu::LoadOp::DontCare});
}

void OcclusionPass::execute(gpu::graph::PassContext& context) {
    PushConstants constants = to_gpu(settings, context, distance);
    constants.light = gpu::bindless_index(context.texture(light));
    constants.visibility = gpu::bindless_index(context.texture(visibility));
    draw_fullscreen(context.commands(), pipeline, constants);
}

gpu::graph::TextureRef AmbientOcclusion::add_passes(gpu::graph::RenderGraph& graph, const SceneImage& scene) {
    const float aspect = static_cast<float>(scene.extent.width) / static_cast<float>(scene.extent.height);
    const float height = std::tan(scene.camera.vertical_fov * 0.5f);
    const OcclusionSettings settings{.view_size = {height * aspect, height},
                                     .radius = scene.camera.occlusion_radius,
                                     .strength = math::min(scene.camera.ambient_occlusion, 1.0f)};
    visibility_pass_.distance = scene.distance;
    visibility_pass_.pipeline = visibility_pipeline;
    visibility_pass_.settings = settings;
    graph.add_pass("ambient occlusion", visibility_pass_);

    occlusion_pass_.light = scene.light;
    occlusion_pass_.distance = scene.distance;
    occlusion_pass_.visibility = visibility_pass_.output();
    occlusion_pass_.pipeline = occlusion_pipeline;
    occlusion_pass_.settings = settings;
    graph.add_pass("apply ambient occlusion", occlusion_pass_);
    return occlusion_pass_.output();
}

} // namespace bytee::render::detail
