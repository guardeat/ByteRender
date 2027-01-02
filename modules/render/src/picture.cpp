#include "picture.hpp"

#include "keep.hpp"
#include "problem_counter.hpp"

#include <bytee/math/scalar.hpp>

#include <algorithm>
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
    const CameraRays rays = camera_rays(camera, aspect);
    return {.sky = sky, .forward = rays.forward, .right = rays.right, .up = rays.up};
}

MeshCommands mesh_commands(const PictureContext& context, std::span<const MeshDraw> draws,
                           std::span<const gpu::GraphicsPipeline> pipelines, std::uint64_t view) noexcept {
    return {.draws = draws, .pipelines = pipelines, .view = view, .skinned_vertices = context.skinned_vertices};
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
    core::Result<gpu::graph::TextureRef> light = add_effects(context);
    if (!light) {
        return std::move(light).error();
    }
    add_tone_map_pass(context, *light);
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
                                        .camera_position = view_.camera.position,
                                        .material_sampler = gpu::bindless_index(context.fixed.samplers.material),
                                        .time = context.frame.time},
                                       casters);
        if (!view) {
            return std::move(view).error();
        }
        ShadowPass& pass = shadow_passes_[i];
        pass.map = map;
        pass.cascade = i;
        pass.resolution = context.fixed.shadow_resolution;
        pass.casters = mesh_commands(context, casters.solid_draws(), context.fixed.pipelines.mesh.shadow, *view);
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
                     .sample_count = context.fixed.sample_count,
                     .time = context.frame.time};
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
    scene_pass_.keeps_depth = has_effects();
    scene_pass_.solid = mesh_commands(context, objects.solid_draws(), context.fixed.pipelines.mesh.scene, *view);
    scene_pass_.transparent =
        mesh_commands(context, objects.transparent_draws(), context.fixed.pipelines.mesh.scene, *view);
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

core::Result<gpu::graph::TextureRef> Picture::add_effects(const PictureContext& context) {
    if (!has_effects()) {
        return scene_pass_.light();
    }
    resolve_pass_.source_light = scene_pass_.light();
    resolve_pass_.source_depth = scene_pass_.depth();
    resolve_pass_.pipeline = context.fixed.pipelines.resolve;
    resolve_pass_.exposure = view_.camera.exposure;
    resolve_pass_.z_near = view_.camera.z_near;
    context.graph.add_pass("resolve", resolve_pass_);

    SceneImage scene{.light = resolve_pass_.light(),
                     .distance = resolve_pass_.distance(),
                     .extent = {.width = extent_.width, .height = extent_.height},
                     .camera = view_.camera};
    for (const Effect& effect : view_.effects) {
        BYTEE_TRY(keep(scene.light, effect.add_passes(context.graph, scene)));
        const gpu::graph::TextureDesc& light = context.graph.texture(scene.light).desc;
        if (light.extent != extent_ || light.sample_count != 1) {
            return core::make_error(core::ErrorCode::InvalidArgument,
                                    "Renderer::draw: an effect returned {} x {} pixels with {} samples, not {} x {} "
                                    "with one",
                                    light.extent.width, light.extent.height, light.sample_count, extent_.width,
                                    extent_.height);
        }
    }
    if (view_.camera.bloom > 0.0f) {
        bloom_.down_pipeline = context.fixed.pipelines.bloom_down;
        bloom_.up_pipeline = context.fixed.pipelines.bloom_up;
        bloom_.sampler = context.fixed.samplers.picture;
        bloom_.strength = std::min(view_.camera.bloom, 1.0f);
        scene.light = bloom_.add_passes(context.graph, scene);
    }
    return scene.light;
}

void Picture::add_tone_map_pass(const PictureContext& context, gpu::graph::TextureRef light) {
    tone_map_pass_.source = light;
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
