#include "visible_scene.hpp"

#include "mesh_data.hpp"
#include "problem_counter.hpp"

#include <algorithm>

namespace bytee::render::detail {

namespace {

MeshGeometry geometry_of(const Mesh& mesh, const GeometryStore& store) noexcept {
    const GeometryStore::Page& page = store.page(mesh.geometry.page);
    return {.page = mesh.geometry.page,
            .indices = page.indices,
            .vertices = VertexSource{.positions = page.positions_address, .attributes = page.attributes_address},
            .first_index = mesh.geometry.indices.first,
            .index_count = mesh.geometry.indices.count,
            .first_vertex = mesh.geometry.vertices.first};
}

// Not whether it is large enough: that is for single objects.
bool any_shows(std::span<const CullVolume> volumes, const Sphere& bounds) noexcept {
    return std::ranges::any_of(volumes, [&bounds](const CullVolume& volume) {
        const SphereTest test = test_sphere(volume, bounds);
        return test.in_front && test.in_view;
    });
}

} // namespace

void VisibleScene::find(const Frame& frame, std::span<const CullVolume> volumes, const AssetStore::Reader& assets,
                        std::vector<Problem>& problems) {
    items_.begin_frame(frame.objects().size() + frame.skinned_objects().size());
    instance_lists_.assign(1, 0);
    collect_objects(frame.objects(), assets, problems);
    collect_skinned_objects(frame, volumes, assets, problems);
    for (const StaticGroupId id : frame.static_groups()) {
        if (const StaticGroup* group = assets.static_group(id)) {
            collect_static_group(*group, volumes, assets, problems);
        } else {
            count_problem(problems, ProblemKind::UnknownStaticGroup, 0);
        }
    }
    items_.finish();

    const auto instance_at = [&](std::uint32_t index) {
        const std::size_t plain_count = frame.objects().size(); // skinned objects are numbered after the others
        const Object& object =
            index < plain_count ? frame.objects()[index] : frame.skinned_objects()[index - plain_count].object;
        const std::uint32_t slot = assets.materials().slot(object.material);
        if (slot == k_plain_material && object.material.is_valid()) {
            count_problem(problems, ProblemKind::UnknownMaterial, object.tag);
        }
        return to_instance(object, slot);
    };
    instances_.clear();
    draw_lists_.resize(std::max(draw_lists_.size(), volumes.size()));
    for (std::size_t i = 0; i < volumes.size(); ++i) {
        draw_lists_[i].cull(items_.items(), volumes[i]);
        draw_lists_[i].build(items_, volumes[i], instances_, instance_at);
    }
}

void VisibleScene::collect_objects(std::span<const Object> objects, const AssetStore::Reader& assets,
                                   std::vector<Problem>& problems) {
    for (std::uint32_t i = 0; i < objects.size(); ++i) {
        const Object& object = objects[i];
        const Mesh* mesh = assets.mesh(object.mesh);
        if (mesh == nullptr) {
            count_problem(problems, ProblemKind::UnknownMesh, object.tag);
            continue;
        }
        const Sphere bounds = transform_sphere(object.transform, mesh->bounds);
        if (!is_finite(bounds)) {
            count_problem(problems, ProblemKind::InvalidTransform, object.tag);
            continue;
        }
        const Surface& surface = assets.materials().surface(assets.materials().slot(object.material));
        if (!shows(surface, object.tint)) {
            continue;
        }
        items_.add({.bounds = bounds, .object = i}, object.mesh.index(),
                   variant_of(surface, is_mirrored(object.transform)),
                   [&] { return geometry_of(*mesh, assets.geometry()); });
    }
}

// Characters nobody sees are not skinned. The others get vertices of their own, so each is drawn by itself.
void VisibleScene::collect_skinned_objects(const Frame& frame, std::span<const CullVolume> volumes,
                                           const AssetStore::Reader& assets, std::vector<Problem>& problems) {
    skin_jobs_.clear();
    joints_.clear();
    skinned_vertex_count_ = 0;
    auto index = static_cast<std::uint32_t>(frame.objects().size());
    for (const SkinnedObject& skinned : frame.skinned_objects()) {
        const std::uint32_t object_index = index++;
        const Object& object = skinned.object;
        const Mesh* mesh = assets.mesh(object.mesh);
        if (mesh == nullptr) {
            count_problem(problems, ProblemKind::UnknownMesh, object.tag);
            continue;
        }
        const std::span<const math::Mat4> joints = frame.joints(skinned);
        if (!mesh->skin || joints.size() < mesh->skin->joint_bounds.size()) {
            count_problem(problems, ProblemKind::WrongJointCount, object.tag);
            continue;
        }
        const Sphere bounds = transform_sphere(object.transform, posed_bounds(mesh->skin->joint_bounds, joints));
        if (!is_finite(bounds)) {
            count_problem(problems, ProblemKind::InvalidTransform, object.tag);
            continue;
        }
        const Surface& surface = assets.materials().surface(assets.materials().slot(object.material));
        if (!shows(surface, object.tint) || !any_shows(volumes, bounds)) {
            continue;
        }
        MeshGeometry geometry = geometry_of(*mesh, assets.geometry());
        const std::uint32_t vertex_count = mesh->geometry.vertices.count;
        skin_jobs_.push_back(
            {.positions = geometry.vertices->positions + std::uint64_t{geometry.first_vertex} * sizeof(math::Vec3),
             .attributes =
                 geometry.vertices->attributes + std::uint64_t{geometry.first_vertex} * sizeof(GpuVertexAttributes),
             .skin = mesh->skin->address,
             .vertex_count = vertex_count,
             .first_joint = static_cast<std::uint32_t>(joints_.size()),
             .first_output = skinned_vertex_count_});
        for (const math::Mat4& joint : joints) {
            joints_.push_back(to_gpu(joint));
        }
        geometry.vertices.reset(); // the skinned ones
        geometry.first_vertex = skinned_vertex_count_;
        skinned_vertex_count_ += vertex_count;
        items_.add_alone({.bounds = bounds, .object = object_index}, variant_of(surface, is_mirrored(object.transform)),
                         geometry);
    }
}

// Whole regions first: what follows then only sees objects near what is shown.
void VisibleScene::collect_static_group(const StaticGroup& group, std::span<const CullVolume> volumes,
                                        const AssetStore::Reader& assets, std::vector<Problem>& problems) {
    const auto list = static_cast<std::uint32_t>(instance_lists_.size());
    instance_lists_.push_back(group.instances_address);
    for (const StaticRegion& region : group.regions) {
        if (!any_shows(volumes, region.bounds)) {
            continue;
        }
        for (std::uint32_t i = region.items.first; i < region.items.first + region.items.count; ++i) {
            const StaticItem& item = group.items[i];
            const Mesh* mesh = assets.mesh(item.mesh);
            if (mesh == nullptr) {
                count_problem(problems, ProblemKind::UnknownMesh, group.objects[i].tag);
                continue;
            }
            const Surface& surface = assets.materials().surface(item.material_slot);
            if (surface.alpha == AlphaMode::Transparent && !shows(surface, group.objects[i].tint)) {
                continue;
            }
            items_.add({.bounds = item.bounds, .object = i, .instance = instance_ref(list, i)}, item.mesh.index(),
                       variant_of(surface, item.mirrored), [&] { return geometry_of(*mesh, assets.geometry()); });
        }
    }
}

} // namespace bytee::render::detail
