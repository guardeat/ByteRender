#pragma once

#include <bytee/gpu/command_list.hpp>
#include <bytee/gpu/handles.hpp>

#include <cstdint>

namespace bytee::render::detail {

// Draws one triangle that covers the picture (shaders/fullscreen.glsl).
template <class PushConstants_>
void draw_fullscreen(gpu::CommandList& commands, gpu::GraphicsPipelineHandle pipeline,
                     const PushConstants_& constants) {
    constexpr std::uint32_t k_corners = 3;
    commands.bind_pipeline(pipeline);
    commands.push_constants(constants);
    commands.draw(k_corners);
}

} // namespace bytee::render::detail
