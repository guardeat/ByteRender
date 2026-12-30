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

bool casts_shadows(const std::optional<Sun>& sun, const Camera& camera) noexcept {
    return sun && sun->intensity > 0.0f && sun->shadow_distance > camera.z_near;
}

GpuCascade to_gpu(const Cascade& cascade) noexcept {
    return {.world_to_shadow = cascade.world_to_shadow,
            .blend_start = cascade.blend_start,
            .end = cascade.end,
            .texel_size = cascade.texel_size};
}

} // namespace

RendererState::RendererState(gpu::Device& device, AssetStore& assets, Pipelines pipelines, Samplers samplers,
                             const RendererDesc& desc)
    : device_(device)
    , assets_(assets)
    , pipelines_(std::move(pipelines))
    , samplers_(std::move(samplers))
    , sample_count_(desc.sample_count)
    , shadow_resolution_(desc.shadow_resolution)
    , buffers_(desc.frames_in_flight) {}

core::Result<void> RendererState::draw(gpu::graph::RenderGraph& graph, const Frame& frame,
                                       std::span<const View> views) {
    BYTEE_TRY(validate(frame, views));
    assets_.begin_draw();
    buffer_index_ = (buffer_index_ + 1) % static_cast<std::uint32_t>(buffers_.size());
    set_up_pictures(graph, frame, views);

    core::Result<FrameAddresses> addresses = find_and_upload(frame);
    if (!addresses) {
        return std::move(addresses).error();
    }
    BYTEE_TRY(add_skin_pass(graph));
    for (std::uint32_t i = 0; i < views.size(); ++i) {
        BYTEE_TRY(add_shadow_passes(graph, pictures_[i], *addresses));
        BYTEE_TRY(add_scene_pass(graph, frame, pictures_[i], i, *addresses));
        add_finishing_passes(graph, frame, pictures_[i], *addresses);
    }
    report_views(std::span{pictures_}.first(views.size()));
    return {};
}

void RendererState::set_up_pictures(const gpu::graph::RenderGraph& graph, const Frame& frame,
                                    std::span<const View> views) {
    volumes_.clear();
    gpu_cascades_.clear();
    for (std::size_t i = 0; i < views.size(); ++i) {
        Picture& picture = pictures_[i];
        picture.view = views[i];
        picture.extent = graph.texture(views[i].target).desc.extent;
        picture.aspect = static_cast<float>(picture.extent.width) / static_cast<float>(picture.extent.height);
        volumes_.push_back(camera_volume(views[i].camera, picture.aspect, picture.extent.height));
    }
    for (Picture& picture : std::span{pictures_}.first(views.size())) {
        picture.cascades.reset();
        if (!casts_shadows(frame.sun, picture.view.camera)) {
            continue;
        }
        picture.first_cascade_volume = static_cast<std::uint32_t>(volumes_.size());
        picture.first_cascade = static_cast<std::uint32_t>(gpu_cascades_.size());
        picture.cascades = fit_cascades(picture.view.camera, picture.aspect, math::normalize(-frame.sun->direction),
                                        {.distance = frame.sun->shadow_distance, .resolution = shadow_resolution_});
        for (const Cascade& cascade : *picture.cascades) {
            volumes_.push_back(cascade.casters);
            gpu_cascades_.push_back(to_gpu(cascade));
        }
    }
}

core::Result<RendererState::FrameAddresses> RendererState::find_and_upload(const Frame& frame) {
    report_.problems.clear();
    core::Result<std::uint64_t> materials = std::uint64_t{0};
    {
        const AssetStore::Reader assets{assets_};
        materials = buffers().write_materials(device_, assets.materials());
        scene_.find(frame, volumes_, assets, report_.problems);
    }
    core::Result<std::uint64_t> instance_lists = buffers().write_instances(device_, scene_);
    core::Result<std::uint64_t> cascades = buffers().write_cascades(device_, gpu_cascades_);
    core::Result<std::uint64_t> lines = buffers().write_lines(device_, frame.line_vertices());
    for (const core::Result<std::uint64_t>* written : {&materials, &instance_lists, &cascades, &lines}) {
        if (!*written) {
            return written->error();
        }
    }
    return FrameAddresses{
        .materials = *materials, .instance_lists = *instance_lists, .cascades = *cascades, .lines = *lines};
}

core::Result<void> RendererState::add_skin_pass(gpu::graph::RenderGraph& graph) {
    skinned_buffer_.reset();
    if (scene_.skin_jobs().empty()) {
        return {};
    }
    core::Result<std::uint64_t> joints = buffers().write_joints(device_, scene_.joints());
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

core::Result<void> RendererState::add_shadow_passes(gpu::graph::RenderGraph& graph, Picture& picture,
                                                    const FrameAddresses& addresses) {
    if (!picture.cascades) {
        return {};
    }
    gpu::graph::TextureRef map;
    for (std::uint32_t i = 0; i < k_cascade_count; ++i) {
        const std::uint32_t volume = picture.first_cascade_volume + i;
        const DrawList& casters = scene_.draw_lists()[volume];
        core::Result<std::uint64_t> view = buffers().write_view(
            device_, volume,
            {.view_projection = (*picture.cascades)[i].world_to_shadow, .instance_lists = addresses.instance_lists},
            casters);
        if (!view) {
            return std::move(view).error();
        }
        ShadowPass& pass = picture.shadow_passes[i];
        pass.map = map;
        pass.cascade = i;
        pass.resolution = shadow_resolution_;
        pass.casters = commands_for(casters, pipelines_.shadow, *view);
        pass.skinned_buffer = skinned_buffer_;
        graph.add_pass("sun shadows", pass);
        map = pass.map; // the first one created it
    }
    return {};
}

core::Result<void> RendererState::add_scene_pass(gpu::graph::RenderGraph& graph, const Frame& frame, Picture& picture,
                                                 std::uint32_t index, const FrameAddresses& addresses) {
    const Camera& camera = picture.view.camera;
    const Sun sun = frame.sun.value_or(Sun{.intensity = 0.0f});
    const DrawList& objects = scene_.draw_lists()[index];
    core::Result<std::uint64_t> view = buffers().write_view(
        device_, index,
        {.view_projection = view_projection(camera, picture.aspect),
         .instance_lists = addresses.instance_lists,
         .materials = addresses.materials,
         .cascades = addresses.cascades + std::uint64_t{picture.first_cascade} * sizeof(GpuCascade),
         .camera_position = camera.position,
         .material_sampler = gpu::bindless_index(samplers_.material),
         .to_sun = math::normalize(-sun.direction),
         .sun_light = sun.color * sun.intensity,
         .environment = frame.background,
         .cascade_count = picture.cascades ? k_cascade_count : 0,
         .shadow_sampler = gpu::bindless_index(samplers_.shadow)},
        objects);
    if (!view) {
        return std::move(view).error();
    }
    ScenePass& pass = picture.scene_pass;
    pass.extent = picture.extent;
    pass.sample_count = sample_count_;
    pass.background = frame.background;
    pass.meshes = commands_for(objects, pipelines_.mesh, *view);
    pass.skinned_buffer = skinned_buffer_;
    pass.shadow_map.reset();
    if (picture.cascades) {
        pass.shadow_map = picture.shadow_passes.front().map;
    }
    graph.add_pass("scene", pass);
    return {};
}

void RendererState::add_finishing_passes(gpu::graph::RenderGraph& graph, const Frame& frame, Picture& picture,
                                         const FrameAddresses& addresses) {
    ToneMapPass& tone_map = picture.tone_map_pass;
    tone_map.source = picture.scene_pass.light();
    tone_map.target = picture.view.target;
    tone_map.pipeline = pipelines_.tone_map;
    tone_map.exposure = picture.view.camera.exposure;
    graph.add_pass("tone map", tone_map);

    if (!frame.line_vertices().empty()) {
        LinePass& lines = picture.line_pass;
        lines.target = picture.view.target;
        lines.pipeline = pipelines_.lines;
        lines.view_projection = view_projection(picture.view.camera, picture.aspect);
        lines.vertices = addresses.lines;
        lines.vertex_count = static_cast<std::uint32_t>(frame.line_vertices().size());
        graph.add_pass("lines", lines);
    }
}

void RendererState::report_views(std::span<const Picture> pictures) {
    report_.views.clear();
    for (std::size_t i = 0; i < pictures.size(); ++i) {
        ViewReport& report = report_.views.emplace_back(scene_.draw_lists()[i].report());
        if (pictures[i].cascades) {
            for (const DrawList& casters :
                 scene_.draw_lists().subspan(pictures[i].first_cascade_volume, k_cascade_count)) {
                const ViewReport shadows = casters.report();
                report.shadow_draw_calls += shadows.draw_calls;
                report.shadow_triangles += shadows.triangles;
            }
        }
    }
}

MeshCommands RendererState::commands_for(const DrawList& objects, const MeshPipelines& pipelines,
                                         std::uint64_t view) const noexcept {
    MeshCommands commands{.draws = objects.draws(),
                          .view = view,
                          .skinned_vertices = skinned_buffer_ ? skinned_vertices_.source(device_) : VertexSource{}};
    for (std::uint32_t i = 0; i < k_mesh_variant_count; ++i) {
        commands.pipelines[i] = pipelines[i];
    }
    return commands;
}

} // namespace bytee::render::detail
