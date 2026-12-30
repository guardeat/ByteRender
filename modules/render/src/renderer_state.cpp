#include "renderer_state.hpp"

#include <utility>

namespace bytee::render::detail {

RendererState::RendererState(gpu::Device& device, AssetStore& assets, Pipelines pipelines,
                             gpu::Sampler material_sampler, std::uint32_t frames_in_flight)
    : device_(device)
    , assets_(assets)
    , pipelines_(std::move(pipelines))
    , material_sampler_(std::move(material_sampler))
    , buffers_(frames_in_flight) {}

core::Result<void> RendererState::draw(gpu::graph::RenderGraph& graph, const Frame& frame,
                                       std::span<const View> views) {
    if (views.empty() || views.size() > k_max_views) {
        return core::make_error(core::ErrorCode::InvalidArgument, "Renderer::draw: {} views, not 1 to {}", views.size(),
                                k_max_views);
    }
    assets_.begin_draw();
    buffer_index_ = (buffer_index_ + 1) % static_cast<std::uint32_t>(buffers_.size());
    {
        const AssetStore::Reader assets{assets_};
        collect_objects(frame, assets);
        BYTEE_TRY(write_materials(assets.materials()));
    }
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

void RendererState::collect_objects(const Frame& frame, const AssetStore::Reader& assets) {
    instances_.clear();
    draws_.clear();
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
        instances_.push_back({.transform = object.transform,
                              .material = assets.materials().gpu_index(object.material).value_or(k_plain_material),
                              .tint = pack_tint(object.tint)});
    }
}

// Materials rarely change: each frame in flight has its copy and writes it again only then.
core::Result<void> RendererState::write_materials(const MaterialTable& materials) {
    FrameBuffers& buffers = buffers_[buffer_index_];
    if (buffers.materials_version == materials.version()) {
        return {};
    }
    core::Result<std::uint64_t> address =
        buffers.materials.write(device_, "materials", std::span{materials.gpu_materials()});
    if (!address) {
        return std::move(address).error();
    }
    buffers.materials_address = *address;
    buffers.materials_version = materials.version();
    return {};
}

core::Result<void> RendererState::add_view(gpu::graph::RenderGraph& graph, const Frame& frame, const View& view,
                                           std::uint32_t index, std::uint64_t instances) {
    const core::Extent3D extent = graph.texture(view.target).desc.extent;
    const float aspect = static_cast<float>(extent.width) / static_cast<float>(extent.height);
    FrameBuffers& buffers = buffers_[buffer_index_];
    const Sun sun = frame.sun.value_or(Sun{.intensity = 0.0f});
    const GpuView data{.view_projection = view_projection(view.camera, aspect),
                       .instances = instances,
                       .materials = buffers.materials_address,
                       .camera_position = view.camera.position,
                       .material_sampler = gpu::bindless_index(material_sampler_),
                       .to_sun = math::normalize(-sun.direction),
                       .sun_light = sun.color * sun.intensity,
                       .environment = frame.background};
    core::Result<std::uint64_t> address = buffers.views[index].write(device_, "view", std::span{&data, 1});
    if (!address) {
        return std::move(address).error();
    }
    ViewPasses& passes = view_passes_[index];
    passes.scene.extent = extent;
    passes.scene.background = frame.background;
    passes.scene.pipeline = pipelines_.mesh;
    passes.scene.view = *address;
    passes.scene.draws = draws_;
    graph.add_pass("scene", passes.scene);

    passes.tone_map.source = passes.scene.light();
    passes.tone_map.target = view.target;
    passes.tone_map.pipeline = pipelines_.tone_map;
    passes.tone_map.exposure = view.camera.exposure;
    graph.add_pass("tone map", passes.tone_map);
    return {};
}

} // namespace bytee::render::detail
