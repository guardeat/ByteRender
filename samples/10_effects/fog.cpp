#include "fog.hpp"

#include "fog.frag.hpp"
#include "fullscreen.vert.hpp"

#include <cstdint>
#include <span>
#include <utility>

namespace core = bytee::core;
namespace gpu = bytee::gpu;
namespace math = bytee::math;
namespace render = bytee::render;

namespace {

struct PushConstants { // fog.frag
    math::Vec3 position;
    render::CameraRays rays;
    math::Vec3 color;
    float density = 0.0f;
    float falloff = 0.0f;
    std::uint32_t light = 0;
    std::uint32_t distance = 0;
};

} // namespace

core::Result<void> Fog::create(gpu::Device& device) {
    core::Result<gpu::GraphicsPipeline> pipeline =
        device.create_graphics_pipeline({.vertex = {.spirv = shaders::fullscreen_vert},
                                         .fragment = {.spirv = shaders::fog_frag},
                                         .color_formats = std::span{&render::k_light_format, 1},
                                         .debug_name = "fog"});
    if (!pipeline) {
        return std::move(pipeline).error();
    }
    pipeline_ = std::move(*pipeline);
    return {};
}

gpu::graph::TextureRef Fog::add_passes(gpu::graph::RenderGraph& graph, const render::SceneImage& scene) {
    scene_ = scene;
    graph.add_pass("fog", *this);
    return output_;
}

void Fog::setup(gpu::graph::PassBuilder& builder) {
    builder.read(scene_.light);
    builder.read(scene_.distance);
    output_ = builder.create_texture("light in fog", builder.desc(scene_.light));
    builder.color_attachment({.texture = output_, .load = gpu::LoadOp::DontCare});
}

void Fog::execute(gpu::graph::PassContext& context) {
    const float aspect = static_cast<float>(scene_.extent.width) / static_cast<float>(scene_.extent.height);
    context.commands().bind_pipeline(pipeline_);
    context.commands().push_constants(PushConstants{.position = scene_.camera.position,
                                                    .rays = render::camera_rays(scene_.camera, aspect),
                                                    .color = color,
                                                    .density = density,
                                                    .falloff = falloff,
                                                    .light = gpu::bindless_index(context.texture(scene_.light)),
                                                    .distance = gpu::bindless_index(context.texture(scene_.distance))});
    context.commands().draw(3);
}
