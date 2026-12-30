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

const Report& Renderer::report() const noexcept {
    return state_->report();
}

core::Result<Renderer> create_renderer(gpu::Device& device, const RendererDesc& desc) {
    if (desc.shadow_resolution < 64 || desc.shadow_resolution > 8192) {
        return core::make_error(core::ErrorCode::InvalidArgument,
                                "create_renderer: shadow_resolution is {}, not 64 to 8192", desc.shadow_resolution);
    }
    if (desc.frames_in_flight == 0) {
        return core::make_error(core::ErrorCode::InvalidArgument, "create_renderer: frames_in_flight is 0");
    }
    core::Result<detail::Pipelines> pipelines = detail::create_pipelines(device, desc.target_format, desc.sample_count);
    if (!pipelines) {
        return std::move(pipelines).error();
    }
    core::Result<detail::Samplers> samplers = detail::create_samplers(device);
    if (!samplers) {
        return std::move(samplers).error();
    }
    core::Result<std::unique_ptr<detail::AssetStore>> store =
        detail::create_asset_store(device, desc.limits, desc.frames_in_flight);
    if (!store) {
        return std::move(store).error();
    }
    auto state =
        std::make_unique<detail::RendererState>(device, **store, std::move(*pipelines), std::move(*samplers), desc);
    return Renderer{Assets{std::move(*store)}, std::move(state)};
}

} // namespace bytee::render
