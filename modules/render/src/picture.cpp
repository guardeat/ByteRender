#include "picture.hpp"

#include "problem_counter.hpp"

#include <bytee/math/scalar.hpp>

#include <cmath>
#include <utility>

namespace bytee::render::detail {

namespace {

bool casts_shadows(const Frame& frame, const Camera& camera) noexcept {
    if (!frame.sun || frame.sun->intensity <= 0.0f || frame.sun->shadow_distance <= camera.z_near) {
        return false;
    }
    const bool has_set = frame.sky && !frame.sky->texture.is_valid() && frame.sun->direction.y >= 0.0f;
    return !has_set;
}

GpuCascade to_gpu(const Cascade& cascade) noexcept {
    return {.world_to_shadow = cascade.world_to_shadow,
            .blend_start = cascade.blend_start,
            .end = cascade.end,
            .texel_size = cascade.texel_size};
}

SkyDraw sky_draw(const Camera& camera, float aspect, std::uint64_t sky) noexcept {
    const float half_height = std::tan(camera.vertical_fov * 0.5f);
    return {.sky = sky,
            .forward = camera.rotation * -math::axis::z,
            .right = camera.rotation * math::axis::x * (half_height * aspect),
            .up = camera.rotation * math::axis::y * half_height};
}

MeshCommands mesh_commands(const PictureContext& context, std::span<const MeshDraw> draws,
                           const MeshPipelines& pipelines, std::uint64_t view) noexcept {
    MeshCommands commands{.draws = draws, .view = view, .skinned_vertices = context.skinned_vertices};
    for (std::size_t i = 0; i < k_mesh_variant_count; ++i) {
        commands.pipelines[i] = pipelines[i];
    }
    return commands;
}

} // namespace

void Picture::begin(const View& view, core::Extent3D extent, Volumes& volumes) {
    view_ = view;
    extent_ = extent;
    aspect_ = static_cast<float>(extent.width) / static_cast<float>(extent.height);
    volume_ = static_cast<std::uint32_t>(volumes.all.size());
    camera_volume_ = camera_volume(view.camera, aspect_, extent.height);
    volumes.all.push_back(camera_volume_);
    cascades_.reset();
}

void Picture::add_cascades(const Frame& frame, std::uint32_t resolution, Volumes& volumes) {
    if (!casts_shadows(frame, view_.camera)) {
        return;
    }
    first_cascade_volume_ = static_cast<std::uint32_t>(volumes.all.size());
    first_cascade_ = static_cast<std::uint32_t>(volumes.cascades.size());
    cascades_ = fit_cascades(view_.camera, aspect_, math::normalize(-frame.sun->direction),
                             {.distance = frame.sun->shadow_distance, .resolution = resolution});
    for (const Cascade& cascade : *cascades_) {
        volumes.all.push_back(cascade.casters);
        volumes.cascades.push_back(to_gpu(cascade));
    }
}

core::Result<void> Picture::add_passes(const PictureContext& context) {
    if (cascades_) {
        BYTEE_TRY(add_shadow_passes(context));
    }
    BYTEE_TRY(add_scene_pass(context));
    add_tone_map_pass(context);
    if (!context.frame.line_vertices().empty()) {
        add_line_pass(context);
    }
    return {};
}

core::Result<void> Picture::add_shadow_passes(const PictureContext& context) {
    gpu::graph::TextureRef map;
    for (std::uint32_t i = 0; i < k_cascade_count; ++i) {
        const std::uint32_t volume = first_cascade_volume_ + i;
        const DrawList& casters = context.scene.draw_lists()[volume];
        core::Result<std::uint64_t> view =
            context.buffers.write_view(context.device, volume,
                                       {.view_projection = (*cascades_)[i].world_to_shadow,
                                        .instance_lists = context.addresses.instance_lists,
                                        .materials = context.addresses.materials,
                                        .material_sampler = gpu::bindless_index(context.fixed.samplers.material)},
                                       casters);
        if (!view) {
            return std::move(view).error();
        }
        ShadowPass& pass = shadow_passes_[i];
        pass.map = map;
        pass.cascade = i;
        pass.resolution = context.fixed.shadow_resolution;
        pass.casters = mesh_commands(context, casters.solid_draws(), context.fixed.pipelines.shadow, *view);
        pass.skinned_buffer = context.skinned_buffer;
        context.graph.add_pass("sun shadows", pass);
        map = pass.map; // the first one created it
    }
    return {};
}

core::Result<void> Picture::add_scene_pass(const PictureContext& context) {
    const DrawList& objects = context.scene.draw_lists()[volume_];
    GpuView gpu_view{.view_projection = view_projection(view_.camera, aspect_),
                     .instance_lists = context.addresses.instance_lists,
                     .materials = context.addresses.materials,
                     .cascades = context.addresses.cascades + std::uint64_t{first_cascade_} * sizeof(GpuCascade),
                     .sky = context.addresses.sky,
                     .sky_light = context.addresses.sky_light,
                     .picture_size = {static_cast<float>(extent_.width), static_cast<float>(extent_.height)},
                     .camera_position = view_.camera.position,
                     .material_sampler = gpu::bindless_index(context.fixed.samplers.material),
                     .cascade_count = cascades_ ? k_cascade_count : 0,
                     .shadow_sampler = gpu::bindless_index(context.fixed.samplers.shadow),
                     .near_depth = view_.camera.z_near,
                     .sample_count = context.fixed.sample_count};
    lights_.build(context.frame, camera_volume_);
    if (lights_.dropped() > 0) {
        count_problem(context.problems, ProblemKind::TooManyLights, 0, lights_.dropped());
    }
    BYTEE_TRY(context.buffers.write_lights(context.device, volume_, lights_, gpu_view));
    core::Result<std::uint64_t> view = context.buffers.write_view(context.device, volume_, gpu_view, objects);
    if (!view) {
        return std::move(view).error();
    }
    scene_pass_.extent = extent_;
    scene_pass_.sample_count = context.fixed.sample_count;
    scene_pass_.solid = mesh_commands(context, objects.solid_draws(), context.fixed.pipelines.mesh, *view);
    scene_pass_.transparent = mesh_commands(context, objects.transparent_draws(), context.fixed.pipelines.mesh, *view);
    scene_pass_.background = context.frame.background;
    scene_pass_.sky.reset();
    if (context.frame.sky) {
        scene_pass_.sky = {.pipeline = context.fixed.pipelines.sky,
                           .draw = sky_draw(view_.camera, aspect_, context.addresses.sky)};
    }
    scene_pass_.sky_light = context.sky_light;
    scene_pass_.skinned_buffer = context.skinned_buffer;
    scene_pass_.shadow_map.reset();
    if (cascades_) {
        scene_pass_.shadow_map = shadow_passes_.front().map;
    }
    context.graph.add_pass("scene", scene_pass_);
    return {};
}

void Picture::add_tone_map_pass(const PictureContext& context) {
    tone_map_pass_.source = scene_pass_.light();
    tone_map_pass_.target = view_.target;
    tone_map_pass_.pipeline = context.fixed.pipelines.tone_map;
    tone_map_pass_.exposure = view_.camera.exposure;
    context.graph.add_pass("tone map", tone_map_pass_);
}

void Picture::add_line_pass(const PictureContext& context) {
    line_pass_.target = view_.target;
    line_pass_.pipeline = context.fixed.pipelines.lines;
    line_pass_.view_projection = view_projection(view_.camera, aspect_);
    line_pass_.vertices = context.addresses.lines;
    line_pass_.vertex_count = static_cast<std::uint32_t>(context.frame.line_vertices().size());
    context.graph.add_pass("lines", line_pass_);
}

ViewReport Picture::report(const VisibleScene& scene) const {
    ViewReport report = scene.draw_lists()[volume_].report();
    if (cascades_) {
        for (const DrawList& casters : scene.draw_lists().subspan(first_cascade_volume_, k_cascade_count)) {
            const ViewReport shadows = casters.report();
            report.shadow_draw_calls += shadows.draw_calls;
            report.shadow_triangles += shadows.triangles;
        }
    }
    return report;
}

} // namespace bytee::render::detail
