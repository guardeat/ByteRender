#include "renderer_state.hpp"

#include <bytee/render/renderer.hpp>

#include <utility>

namespace bytee::render {

Renderer::Renderer(Assets assets, std::unique_ptr<detail::RendererState> state) noexcept
    : assets_(std::move(assets))
    , state_(std::move(state)) {}

Renderer::~Renderer() = default;
Renderer::Renderer(Renderer&&) noexcept = default;
Renderer& Renderer::operator=(Renderer&&) noexcept = default;

core::Result<void> Renderer::draw(gpu::graph::RenderGraph& graph, const Frame& frame, std::span<const View> views) {
    return state_->draw(graph, frame, views);
}

core::Result<Renderer> create_renderer(gpu::Device& device, const RendererDesc& desc) {
    if (desc.frames_in_flight == 0) {
        return core::make_error(core::ErrorCode::InvalidArgument, "create_renderer: frames_in_flight is 0");
    }
    core::Result<detail::Pipelines> pipelines = detail::create_pipelines(device, desc.target_format);
    if (!pipelines) {
        return std::move(pipelines).error();
    }
    Assets assets{device, desc.limits, desc.frames_in_flight};
    auto state =
        std::make_unique<detail::RendererState>(device, assets.store(), std::move(*pipelines), desc.frames_in_flight);
    return Renderer{std::move(assets), std::move(state)};
}

} // namespace bytee::render
