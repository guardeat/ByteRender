#include "renderer_state.hpp"

#include <utility>

namespace bytee::render::detail {

namespace {

core::Result<void> validate(const Frame& frame, std::span<const View> views) {
    if (views.empty() || views.size() > k_max_views) {
        return core::make_error(core::ErrorCode::InvalidArgument, "Renderer::draw: {} views, not 1 to {}", views.size(),
                                k_max_views);
    }
    if (const std::size_t count = frame.objects().size() + frame.skinned_objects().size(); count > k_max_instances) {
        return core::make_error(core::ErrorCode::InvalidArgument, "Renderer::draw: {} objects, more than {}", count,
                                k_max_instances);
    }
    if (frame.static_groups().size() >= k_max_instance_lists) {
        return core::make_error(core::ErrorCode::InvalidArgument, "Renderer::draw: {} static groups, more than {}",
                                frame.static_groups().size(), k_max_instance_lists - 1);
    }
    return {};
}

core::Extent3D extent_of(const gpu::graph::RenderGraph& graph, const View& view) {
    return graph.texture(view.target).desc.extent;
}

float aspect_of(core::Extent3D extent) noexcept {
    return static_cast<float>(extent.width) / static_cast<float>(extent.height);
}

} // namespace

RendererState::RendererState(gpu::Device& device, AssetStore& assets, Pipelines pipelines,
                             gpu::Sampler material_sampler, std::uint32_t frames_in_flight, std::uint32_t sample_count)
    : device_(device)
    , assets_(assets)
    , pipelines_(std::move(pipelines))
    , material_sampler_(std::move(material_sampler))
    , buffers_(frames_in_flight)
    , sample_count_(sample_count) {}

core::Result<void> RendererState::draw(gpu::graph::RenderGraph& graph, const Frame& frame,
                                       std::span<const View> views) {
    BYTEE_TRY(validate(frame, views));
    assets_.begin_draw();
    buffer_index_ = (buffer_index_ + 1) % static_cast<std::uint32_t>(buffers_.size());

    volumes_.clear();
    for (const View& view : views) {
        const core::Extent3D extent = extent_of(graph, view);
        volumes_.push_back(camera_volume(view.camera, aspect_of(extent), extent.height));
    }
    report_.problems.clear();
    core::Result<std::uint64_t> materials = std::uint64_t{0};
    {
        const AssetStore::Reader assets{assets_};
        materials = write_materials(assets.materials());
        scene_.find(frame, volumes_, assets, report_.problems);
    }
    core::Result<std::uint64_t> instance_lists = write_instances();
    core::Result<std::uint64_t> lines = buffers().lines.write(device_, "lines", frame.line_vertices());
    for (const core::Result<std::uint64_t>* written : {&materials, &instance_lists, &lines}) {
        if (!*written) {
            return written->error();
        }
    }
    BYTEE_TRY(add_skin_pass(graph));
    report_.views.clear();
    for (std::uint32_t i = 0; i < views.size(); ++i) {
        BYTEE_TRY(add_picture(graph, frame, views[i], i,
                              {.instance_lists = *instance_lists, .materials = *materials, .lines = *lines}));
        report_.views.push_back(scene_.draw_lists()[i].report());
    }
    return {};
}

// Materials rarely change: each frame in flight has its copy and writes it again only then.
core::Result<std::uint64_t> RendererState::write_materials(const MaterialTable& materials) {
    if (buffers().materials_version != materials.version()) {
        core::Result<std::uint64_t> address =
            buffers().materials.write(device_, "materials", std::span{materials.gpu_materials()});
        if (!address) {
            return address;
        }
        buffers().materials_address = *address;
        buffers().materials_version = materials.version();
    }
    return buffers().materials_address;
}

core::Result<std::uint64_t> RendererState::write_instances() {
    core::Result<std::uint64_t> instances = buffers().instances.write(device_, "instances", scene_.instances());
    if (!instances) {
        return instances;
    }
    scene_.instance_lists()[k_frame_instances] = *instances;
    return buffers().instance_lists.write(device_, "instance lists",
                                          std::span<const std::uint64_t>{scene_.instance_lists()});
}

core::Result<void> RendererState::add_skin_pass(gpu::graph::RenderGraph& graph) {
    skinned_buffer_.reset();
    if (scene_.skin_jobs().empty()) {
        return {};
    }
    core::Result<std::uint64_t> joints = buffers().joints.write(device_, "joints", scene_.joints());
    if (!joints) {
        return std::move(joints).error();
    }
    BYTEE_TRY(skinned_vertices_.reserve(device_, scene_.skinned_vertex_count()));
    skinned_buffer_ =
        graph.import_buffer("skinned vertices", skinned_vertices_.buffer(),
                            {.before = gpu::ResourceState::ShaderRead, .after = gpu::ResourceState::ShaderRead});
    const VertexSource output = skinned_vertices_.source(device_);
    skin_pass_.output = *skinned_buffer_;
    skin_pass_.pipeline = pipelines_.skin;
    skin_pass_.output_positions = output.positions;
    skin_pass_.output_attributes = output.attributes;
    skin_pass_.joints = *joints;
    skin_pass_.jobs = scene_.skin_jobs();
    graph.add_pass("skin", skin_pass_);
    return {};
}

core::Result<void> RendererState::add_picture(gpu::graph::RenderGraph& graph, const Frame& frame, const View& view,
                                              std::uint32_t index, const FrameAddresses& addresses) {
    const DrawList& objects = scene_.draw_lists()[index];
    core::Result<std::uint64_t> visible =
        buffers().visible[index].write(device_, "visible instances", objects.visible_instances());
    if (!visible) {
        return std::move(visible).error();
    }
    const core::Extent3D extent = extent_of(graph, view);
    const math::Mat4 matrix = view_projection(view.camera, aspect_of(extent));
    const Sun sun = frame.sun.value_or(Sun{.intensity = 0.0f});
    const GpuView data{.view_projection = matrix,
                       .visible = *visible,
                       .instance_lists = addresses.instance_lists,
                       .materials = addresses.materials,
                       .camera_position = view.camera.position,
                       .material_sampler = gpu::bindless_index(material_sampler_),
                       .to_sun = math::normalize(-sun.direction),
                       .sun_light = sun.color * sun.intensity,
                       .environment = frame.background};
    core::Result<std::uint64_t> address = buffers().views[index].write(device_, "view", std::span{&data, 1});
    if (!address) {
        return std::move(address).error();
    }

    PicturePasses& passes = pictures_[index];
    passes.scene.extent = extent;
    passes.scene.sample_count = sample_count_;
    passes.scene.background = frame.background;
    for (std::uint32_t i = 0; i < k_mesh_variant_count; ++i) {
        passes.scene.pipelines[i] = pipelines_.mesh[i];
    }
    passes.scene.view = *address;
    passes.scene.draws = objects.draws();
    passes.scene.skinned_buffer = skinned_buffer_;
    passes.scene.skinned_vertices = skinned_buffer_ ? skinned_vertices_.source(device_) : VertexSource{};
    graph.add_pass("scene", passes.scene);

    passes.tone_map.source = passes.scene.light();
    passes.tone_map.target = view.target;
    passes.tone_map.pipeline = pipelines_.tone_map;
    passes.tone_map.exposure = view.camera.exposure;
    graph.add_pass("tone map", passes.tone_map);

    if (!frame.line_vertices().empty()) {
        passes.lines.target = view.target;
        passes.lines.pipeline = pipelines_.lines;
        passes.lines.view_projection = matrix;
        passes.lines.vertices = addresses.lines;
        passes.lines.vertex_count = static_cast<std::uint32_t>(frame.line_vertices().size());
        graph.add_pass("lines", passes.lines);
    }
    return {};
}

} // namespace bytee::render::detail
