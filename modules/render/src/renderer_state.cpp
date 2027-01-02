#include "renderer_state.hpp"

#include "problem_counter.hpp"

#include <bytee/render/detail/keep.hpp>

#include <utility>

namespace bytee::render::detail {

namespace {

static_assert(k_max_frame_objects <= k_max_instances);
static_assert(k_max_frame_static_groups < k_max_instance_lists); // one list is the frame's own

core::Result<void> validate(const Frame& frame, std::span<const View> views) {
    if (views.empty() || views.size() > k_max_views) {
        return core::make_error(core::ErrorCode::InvalidArgument, "Renderer::draw: {} views, not 1 to {}", views.size(),
                                k_max_views);
    }
    if (const std::size_t count = frame.objects().size() + frame.skinned_objects().size();
        count > k_max_frame_objects) {
        return core::make_error(core::ErrorCode::InvalidArgument, "Renderer::draw: {} objects, more than {}", count,
                                k_max_frame_objects);
    }
    if (frame.static_groups().size() > k_max_frame_static_groups) {
        return core::make_error(core::ErrorCode::InvalidArgument, "Renderer::draw: {} static groups, more than {}",
                                frame.static_groups().size(), k_max_frame_static_groups);
    }
    return {};
}

// `texture`: that of the frame's sky, if there is one.
GpuSky to_gpu(const Frame& frame, const gpu::Texture* texture, const gpu::Sampler& sampler) noexcept {
    const Sun sun = frame.sun.value_or(Sun{.intensity = 0.0f});
    GpuSky sky{.color = frame.background,
               .to_sun = math::normalize(-sun.direction),
               .sun_light = sun.color * sun.intensity,
               .kind = SkyKind::Plain,
               .sampler = gpu::bindless_index(sampler)};
    if (frame.sky) {
        sky.kind = SkyKind::Air;
        sky.color = frame.sky->ground;
        sky.intensity = frame.sky->intensity;
        sky.haze = frame.sky->haze;
    }
    if (texture != nullptr) {
        sky.kind = SkyKind::Texture;
        sky.texture = gpu::bindless_index(*texture);
    }
    return sky;
}

} // namespace

RendererState::RendererState(gpu::Device& device, AssetStore& assets, FixedResources fixed,
                             std::uint32_t frames_in_flight)
    : device_(device)
    , assets_(assets)
    , fixed_(std::move(fixed))
    , buffers_(frames_in_flight) {}

core::Result<void> RendererState::draw(gpu::graph::RenderGraph& graph, const Frame& frame, std::span<const View> views,
                                       const ParallelFor& parallel_for) {
    BYTEE_TRY(validate(frame, views));
    report_.problems.clear();
    report_.views.clear();
    const std::uint32_t last_buffer_index = buffer_index_;
    buffer_index_ = (buffer_index_ + 1) % static_cast<std::uint32_t>(buffers_.size());
    assets_.begin_draw();
    core::Result<void> added = add_passes(graph, frame, views, parallel_for);
    if (!added) { // The GPU never sees this draw. The next one takes its place, or it would meet frames still in
                  // flight.
        assets_.cancel_draw();
        buffer_index_ = last_buffer_index;
    }
    return added;
}

core::Result<void> RendererState::add_passes(gpu::graph::RenderGraph& graph, const Frame& frame,
                                             std::span<const View> views, const ParallelFor& parallel_for) {
    begin_pictures(graph, frame, views);

    FrameAddresses addresses;
    BYTEE_TRY(keep(addresses, prepare(frame, parallel_for)));
    const gpu::graph::BufferRef sky_light = add_sky_light_pass(graph, addresses);
    std::optional<gpu::graph::BufferRef> skinned;
    BYTEE_TRY(keep(skinned, add_skin_pass(graph)));
    const PictureContext context{.device = device_,
                                 .graph = graph,
                                 .frame = frame,
                                 .scene = scene_,
                                 .fixed = fixed_,
                                 .buffers = buffers(),
                                 .addresses = addresses,
                                 .sky_light = sky_light,
                                 .skinned_buffer = skinned,
                                 .skinned_vertices = skinned ? skinned_vertices_.source(device_) : VertexSource{},
                                 .problems = report_.problems};
    for (Picture& picture : std::span{pictures_}.first(views.size())) {
        BYTEE_TRY(picture.add_passes(context));
        report_.views.push_back(picture.report(scene_));
    }
    return {};
}

void RendererState::begin_pictures(const gpu::graph::RenderGraph& graph, const Frame& frame,
                                   std::span<const View> views) {
    volumes_.all.clear();
    volumes_.cascades.clear();
    for (std::size_t i = 0; i < views.size(); ++i) {
        pictures_[i].begin(views[i], graph.texture(views[i].target).desc.extent, volumes_);
    }
    for (Picture& picture : std::span{pictures_}.first(views.size())) {
        picture.add_cascades(frame, fixed_.shadow_resolution, volumes_);
    }
}

core::Result<FrameAddresses> RendererState::prepare(const Frame& frame, const ParallelFor& parallel_for) {
    FrameAddresses addresses{.sky_light = device_.info(fixed_.sky_light).device_address};
    GpuSky sky;
    {
        const AssetStore::Reader assets{assets_};
        BYTEE_TRY(keep(addresses.materials, buffers().write_materials(device_, assets.materials())));
        scene_.find(frame, volumes_.all, assets, report_.problems, parallel_for);

        const SkyTextureId sky_texture = frame.sky ? frame.sky->texture : SkyTextureId{};
        sky = to_gpu(frame, assets.sky_texture(sky_texture), fixed_.samplers.material);
        if (sky_texture.is_valid() && sky.kind != SkyKind::Texture) {
            count_problem(report_.problems, ProblemKind::UnknownSkyTexture, 0);
        }
    }
    BYTEE_TRY(keep(addresses.instance_lists, buffers().write_instances(device_, scene_)));
    BYTEE_TRY(keep(addresses.cascades, buffers().write_cascades(device_, volumes_.cascades)));
    BYTEE_TRY(keep(addresses.lines, buffers().write_lines(device_, frame.line_vertices())));
    BYTEE_TRY(keep(addresses.sky, buffers().write_sky(device_, sky)));
    return addresses;
}

gpu::graph::BufferRef RendererState::add_sky_light_pass(gpu::graph::RenderGraph& graph,
                                                        const FrameAddresses& addresses) {
    sky_light_pass_.output =
        graph.import_buffer("sky light", fixed_.sky_light,
                            {.before = gpu::ResourceState::ShaderRead, .after = gpu::ResourceState::ShaderRead});
    sky_light_pass_.pipeline = fixed_.pipelines.sky_light;
    sky_light_pass_.sky = addresses.sky;
    sky_light_pass_.sky_light = addresses.sky_light;
    graph.add_pass("sky light", sky_light_pass_);
    return sky_light_pass_.output;
}

core::Result<std::optional<gpu::graph::BufferRef>> RendererState::add_skin_pass(gpu::graph::RenderGraph& graph) {
    if (scene_.skin_jobs().empty()) {
        return std::nullopt;
    }
    std::uint64_t joints = 0;
    BYTEE_TRY(keep(joints, buffers().write_joints(device_, scene_.joints())));
    BYTEE_TRY(skinned_vertices_.reserve(device_, scene_.skinned_vertex_count()));
    const VertexSource output = skinned_vertices_.source(device_);
    skin_pass_.output =
        graph.import_buffer("skinned vertices", skinned_vertices_.buffer(),
                            {.before = gpu::ResourceState::ShaderRead, .after = gpu::ResourceState::ShaderRead});
    skin_pass_.pipeline = fixed_.pipelines.skin;
    skin_pass_.output_positions = output.positions;
    skin_pass_.output_attributes = output.attributes;
    skin_pass_.joints = joints;
    skin_pass_.jobs = scene_.skin_jobs();
    graph.add_pass("skin", skin_pass_);
    return skin_pass_.output;
}

} // namespace bytee::render::detail
