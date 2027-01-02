#include "renderer_state.hpp"

#include <bytee/render/renderer.hpp>

#include <utility>
#include <vector>

namespace bytee::render {

Renderer::Renderer(Assets assets, std::unique_ptr<detail::RendererState> state) noexcept
    : assets_(std::move(assets))
    , state_(std::move(state)) {}

Renderer::~Renderer() = default;
Renderer::Renderer(Renderer&&) noexcept = default;
Renderer& Renderer::operator=(Renderer&&) noexcept = default;

core::Result<void> Renderer::draw(gpu::graph::RenderGraph& graph, const Frame& frame, std::span<const View> views,
                                  const ParallelFor& parallel_for) {
    return state_->draw(graph, frame, views, parallel_for);
}

const Report& Renderer::report() const noexcept {
    return state_->report();
}

core::Result<Renderer> create_renderer(gpu::Device& device, const RendererDesc& desc) {
    core::Result<detail::FixedResources> fixed = detail::create_fixed_resources(device, desc);
    if (!fixed) {
        return std::move(fixed).error();
    }
    std::vector<detail::KnownSurface> surfaces;
    for (const Surface& surface : desc.surfaces) {
        surfaces.push_back({.id = surface, .moves_vertices = surface.moves_vertices()});
    }
    core::Result<std::unique_ptr<detail::AssetStore>> store =
        detail::create_asset_store(device, desc.limits, std::move(surfaces), desc.frames_in_flight);
    if (!store) {
        return std::move(store).error();
    }
    auto state = std::make_unique<detail::RendererState>(device, **store, std::move(*fixed), desc.frames_in_flight);
    return Renderer{Assets{std::move(*store)}, std::move(state)};
}

} // namespace bytee::render
