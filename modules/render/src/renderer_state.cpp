#include "renderer_state.hpp"

#include <utility>

namespace bytee::render::detail {

RendererState::RendererState(gpu::Device& device, AssetStore& assets, Pipelines pipelines,
                             std::uint32_t frames_in_flight)
    : device_(device)
    , assets_(assets)
    , pipelines_(std::move(pipelines))
    , buffers_(frames_in_flight) {}

core::Result<void> RendererState::draw(gpu::graph::RenderGraph& graph, const Frame& frame,
                                       std::span<const View> views) {
    if (views.empty() || views.size() > k_max_views) {
        return core::make_error(core::ErrorCode::InvalidArgument, "Renderer::draw: {} views, not 1 to {}", views.size(),
                                k_max_views);
    }
    assets_.begin_draw();
    buffer_index_ = (buffer_index_ + 1) % static_cast<std::uint32_t>(buffers_.size());
    collect_objects(frame);
    core::Result<std::uint64_t> instances =
        buffers_[buffer_index_].instances.write(device_, "instances", std::span{std::as_const(instances_)});
    if (!instances) {
        return std::move(instances).error();
    }
    for (std::uint32_t i = 0; i < views.size(); ++i) {
        BYTEE_TRY(add_view(graph, frame, views[i], i, *instances));
    }
    return {};
}

void RendererState::collect_objects(const Frame& frame) {
    instances_.clear();
    draws_.clear();
    const AssetStore::Reader assets{assets_};
    for (const Object& object : frame.objects()) {
        const Mesh* mesh = assets.mesh(object.mesh);
        if (mesh == nullptr) {
            continue;
        }
        const GeometryStore::Page& page = assets.geometry().page(mesh->geometry.page);
        draws_.push_back({.indices = page.indices,
                          .positions = page.positions_address,
                          .attributes = page.attributes_address,
                          .first_index = mesh->geometry.indices.first,
                          .index_count = mesh->geometry.indices.count,
                          .first_vertex = mesh->geometry.vertices.first,
                          .first_instance = static_cast<std::uint32_t>(instances_.size()),
                          .instance_count = 1});
        instances_.push_back({.transform = object.transform, .tint = pack_tint(object.tint)});
    }
}

core::Result<void> RendererState::add_view(gpu::graph::RenderGraph& graph, const Frame& frame, const View& view,
                                           std::uint32_t index, std::uint64_t instances) {
    const core::Extent3D extent = graph.texture(view.target).desc.extent;
    const float aspect = static_cast<float>(extent.width) / static_cast<float>(extent.height);
    const GpuView data{.view_projection = view_projection(view.camera, aspect), .instances = instances};
    core::Result<std::uint64_t> address =
        buffers_[buffer_index_].views[index].write(device_, "view", std::span{&data, 1});
    if (!address) {
        return std::move(address).error();
    }
    ScenePass& pass = scene_passes_[index];
    pass.target = view.target;
    pass.background = frame.background;
    pass.pipeline = pipelines_.mesh;
    pass.view = *address;
    pass.draws = draws_;
    graph.add_pass("scene", pass);
    return {};
}

} // namespace bytee::render::detail
