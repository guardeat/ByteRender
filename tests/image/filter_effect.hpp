#pragma once

// The simplest effect there is, for tests: light * factor + offset + distance * per_distance.

#include "filter.frag.hpp"
#include "fullscreen.vert.hpp"

#include <bytee/gpu/device.hpp>
#include <bytee/math/vec.hpp>
#include <bytee/render/effect.hpp>

#include <cstdint>
#include <span>
#include <utility>

namespace bytee::render::tests {

class FilterEffect {
private:
    gpu::GraphicsPipeline pipeline_;
    SceneImage scene_;
    gpu::graph::TextureRef output_;

public:
    math::Vec3 factor{1.0f, 1.0f, 1.0f};
    math::Vec3 offset;
    float per_distance = 0.0f;
    std::uint32_t shrink = 1; // the output is so many times smaller: wrong

    explicit FilterEffect(gpu::GraphicsPipeline pipeline)
        : pipeline_(std::move(pipeline)) {}

    [[nodiscard]] static core::Result<gpu::GraphicsPipeline> create_pipeline(gpu::Device& device) {
        return device.create_graphics_pipeline({.vertex = {.spirv = shaders::fullscreen_vert},
                                                .fragment = {.spirv = shaders::filter_frag},
                                                .color_formats = std::span{&k_light_format, 1},
                                                .debug_name = "filter"});
    }

    gpu::graph::TextureRef add_passes(gpu::graph::RenderGraph& graph, const SceneImage& scene) {
        scene_ = scene;
        graph.add_pass("filter", *this);
        return output_;
    }

    void setup(gpu::graph::PassBuilder& builder) {
        builder.read(scene_.light);
        builder.read(scene_.distance);
        output_ = builder.create_texture(
            "filtered", {.extent = {.width = scene_.extent.width / shrink, .height = scene_.extent.height / shrink},
                         .format = k_light_format});
        builder.color_attachment({.texture = output_, .load = gpu::LoadOp::DontCare});
    }
    void execute(gpu::graph::PassContext& context) {
        struct PushConstants {
            math::Vec3 factor;
            math::Vec3 offset;
            float per_distance = 0.0f;
            std::uint32_t light = 0;
            std::uint32_t distance = 0;
        };
        context.commands().bind_pipeline(pipeline_);
        context.commands().push_constants(
            PushConstants{.factor = factor,
                          .offset = offset,
                          .per_distance = per_distance,
                          .light = gpu::bindless_index(context.texture(scene_.light)),
                          .distance = gpu::bindless_index(context.texture(scene_.distance))});
        context.commands().draw(3);
    }
};

} // namespace bytee::render::tests
