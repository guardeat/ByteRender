#include "renderer_state.hpp"

#include "mesh_data.hpp"
#include "problem_counter.hpp"

#include <algorithm>
#include <utility>

namespace bytee::render::detail {

namespace {

MeshGeometry geometry_of(const Mesh& mesh, const GeometryStore& store) noexcept {
    const GeometryStore::Page& page = store.page(mesh.geometry.page);
    return {.page = mesh.geometry.page,
            .indices = page.indices,
            .positions = page.positions_address,
            .attributes = page.attributes_address,
            .first_index = mesh.geometry.indices.first,
            .index_count = mesh.geometry.indices.count,
            .first_vertex = mesh.geometry.vertices.first};
}

float aspect_of(core::Extent3D extent) noexcept {
    return static_cast<float>(extent.width) / static_cast<float>(extent.height);
}

} // namespace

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
    if (frame.static_groups().size() >= k_max_instance_lists) {
        return core::make_error(core::ErrorCode::InvalidArgument, "Renderer::draw: {} static groups, more than {}",
                                frame.static_groups().size(), k_max_instance_lists - 1);
    }
    if (frame.objects().size() > k_max_instances) {
        return core::make_error(core::ErrorCode::InvalidArgument, "Renderer::draw: {} objects, more than {}",
                                frame.objects().size(), k_max_instances);
    }
    assets_.begin_draw();
    buffer_index_ = (buffer_index_ + 1) % static_cast<std::uint32_t>(buffers_.size());
    {
        const AssetStore::Reader assets{assets_};
        BYTEE_TRY(write_materials(assets.materials()));
        find_visible(graph, frame, views, assets);
    }
    core::Result<std::uint64_t> instance_lists = write_instances();
    if (!instance_lists) {
        return std::move(instance_lists).error();
    }
    for (std::uint32_t i = 0; i < views.size(); ++i) {
        const core::Extent3D extent = graph.texture(views[i].target).desc.extent;
        BYTEE_TRY(write_view(frame, views[i].camera, extent, i, *instance_lists));
        add_passes(graph, views[i], i);
    }
    return {};
}

void RendererState::find_visible(gpu::graph::RenderGraph& graph, const Frame& frame, std::span<const View> views,
                                 const AssetStore::Reader& assets) {
    for (std::size_t i = 0; i < views.size(); ++i) {
        const core::Extent3D extent = graph.texture(views[i].target).desc.extent;
        volumes_[i] = camera_volume(views[i].camera, aspect_of(extent), extent.height);
    }
    const std::span<const CullVolume> volumes = std::span{volumes_}.first(views.size());

    report_.problems.clear();
    items_.begin_frame(frame.objects().size());
    instance_lists_.assign(1, 0); // k_frame_instances: written last
    collect_objects(frame.objects(), assets);
    for (const StaticGroupId id : frame.static_groups()) {
        if (const StaticGroup* group = assets.static_group(id)) {
            collect_static_group(*group, volumes, assets);
        } else {
            count_problem(report_.problems, ProblemKind::UnknownStaticGroup, 0);
        }
    }
    items_.finish();

    instances_.clear();
    report_.views.clear();
    for (std::size_t i = 0; i < volumes.size(); ++i) {
        pictures_[i].objects.cull(items_.items(), volumes[i]);
        pictures_[i].objects.build(items_, instances_, [&](std::uint32_t index) {
            const Object& object = frame.objects()[index];
            const std::uint32_t slot = assets.materials().slot(object.material);
            if (slot == k_plain_material && object.material.is_valid()) {
                count_problem(report_.problems, ProblemKind::UnknownMaterial, object.tag);
            }
            return to_instance(object, slot);
        });
        report_.views.push_back(pictures_[i].objects.report());
    }
}

void RendererState::collect_objects(std::span<const Object> objects, const AssetStore::Reader& assets) {
    for (std::uint32_t i = 0; i < objects.size(); ++i) {
        const Object& object = objects[i];
        const Mesh* mesh = assets.mesh(object.mesh);
        if (mesh == nullptr) {
            count_problem(report_.problems, ProblemKind::UnknownMesh, object.tag);
            continue;
        }
        const Sphere bounds = transform_sphere(object.transform, mesh->bounds);
        if (!is_finite(bounds)) {
            count_problem(report_.problems, ProblemKind::InvalidTransform, object.tag);
            continue;
        }
        items_.add(i, bounds, object.mesh.index(), variant_of(object.transform), {},
                   [&] { return geometry_of(*mesh, assets.geometry()); });
    }
}

// Whole regions first: the views' own culling then only sees objects near what they show.
void RendererState::collect_static_group(const StaticGroup& group, std::span<const CullVolume> volumes,
                                         const AssetStore::Reader& assets) {
    const auto list = static_cast<std::uint32_t>(instance_lists_.size());
    instance_lists_.push_back(group.instances_address);
    for (const StaticRegion& region : group.regions) {
        const bool visible = std::ranges::any_of(volumes, [&region](const CullVolume& volume) {
            const SphereTest test = test_sphere(volume, region.bounds);
            return test.in_front && test.in_view;
        });
        if (!visible) {
            continue;
        }
        for (std::uint32_t i = region.items.first; i < region.items.first + region.items.count; ++i) {
            const StaticItem& item = group.items[i];
            const Mesh* mesh = assets.mesh(item.mesh);
            if (mesh == nullptr) {
                count_problem(report_.problems, ProblemKind::UnknownMesh, group.objects[i].tag);
                continue;
            }
            items_.add(i, item.bounds, item.mesh.index(), item.variant, instance_ref(list, i),
                       [&] { return geometry_of(*mesh, assets.geometry()); });
        }
    }
}

core::Result<std::uint64_t> RendererState::write_instances() {
    FrameBuffers& buffers = buffers_[buffer_index_];
    core::Result<std::uint64_t> instances = buffers.instances.write(device_, "instances", instances_.instances());
    if (!instances) {
        return instances;
    }
    instance_lists_[k_frame_instances] = *instances;
    return buffers.instance_lists.write(device_, "instance lists", std::span{std::as_const(instance_lists_)});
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

core::Result<void> RendererState::write_view(const Frame& frame, const Camera& camera, core::Extent3D extent,
                                             std::uint32_t index, std::uint64_t instance_lists) {
    FrameBuffers& buffers = buffers_[buffer_index_];
    core::Result<std::uint64_t> visible =
        buffers.visible[index].write(device_, "visible instances", pictures_[index].objects.visible_instances());
    if (!visible) {
        return std::move(visible).error();
    }
    const Sun sun = frame.sun.value_or(Sun{.intensity = 0.0f});
    const GpuView data{.view_projection = view_projection(camera, aspect_of(extent)),
                       .visible = *visible,
                       .instance_lists = instance_lists,
                       .materials = buffers.materials_address,
                       .camera_position = camera.position,
                       .material_sampler = gpu::bindless_index(material_sampler_),
                       .to_sun = math::normalize(-sun.direction),
                       .sun_light = sun.color * sun.intensity,
                       .environment = frame.background};
    core::Result<std::uint64_t> address = buffers.views[index].write(device_, "view", std::span{&data, 1});
    if (!address) {
        return std::move(address).error();
    }
    pictures_[index].scene.view = *address;
    pictures_[index].scene.background = frame.background;
    return {};
}

void RendererState::add_passes(gpu::graph::RenderGraph& graph, const View& view, std::uint32_t index) {
    Picture& picture = pictures_[index];
    picture.scene.extent = graph.texture(view.target).desc.extent;
    for (std::uint32_t i = 0; i < k_mesh_variant_count; ++i) {
        picture.scene.pipelines[i] = pipelines_.mesh[i];
    }
    picture.scene.draws = picture.objects.draws();
    graph.add_pass("scene", picture.scene);

    picture.tone_map.source = picture.scene.light();
    picture.tone_map.target = view.target;
    picture.tone_map.pipeline = pipelines_.tone_map;
    picture.tone_map.exposure = view.camera.exposure;
    graph.add_pass("tone map", picture.tone_map);
}

} // namespace bytee::render::detail
