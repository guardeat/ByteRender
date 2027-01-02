#include "visible_scene.hpp"

#include "look_up.hpp"
#include "mesh_data.hpp"
#include "problem_counter.hpp"

#include <algorithm>
#include <atomic>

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
                        std::vector<Problem>& problems, const ParallelFor& parallel_for) {
    items_.begin_frame(frame.objects().size() + frame.skinned_objects().size());
    instance_lists_.assign(1, 0);
    add_objects(frame.objects(), assets, problems, parallel_for);
    add_skinned_objects(frame, volumes, assets, problems);
    add_static_groups(frame, volumes, assets, problems, parallel_for);
    items_.finish();
    make_draw_lists(frame, volumes, assets, parallel_for);
}

// Problems are rare: the threads only find out that there are some, and a second look then counts them in order.
void VisibleScene::add_objects(std::span<const Object> objects, const AssetStore::Reader& assets,
                               std::vector<Problem>& problems, const ParallelFor& parallel_for) {
    constexpr std::size_t k_range_size = 1024;
    const std::span<SceneItem> items = items_.add(objects.size());
    std::atomic<bool> has_problems = false;
    parallel_for(objects.size(), k_range_size, [&](std::size_t begin, std::size_t end) {
        for (std::size_t i = begin; i < end; ++i) {
            items[i] = look_up(objects[i], static_cast<std::uint32_t>(i), assets,
                               [&](ProblemKind) { has_problems.store(true, std::memory_order_relaxed); });
        }
    });
    items_.find_batches(items, [&](const SceneItem& item) {
        return geometry_of(*assets.mesh(objects[item.object].mesh), assets.geometry());
    });
    if (has_problems) {
        for (const Object& object : objects) {
            static_cast<void>(
                look_up(object, 0, assets, [&](ProblemKind kind) { count_problem(problems, kind, object.tag); }));
        }
    }
}

// Characters nobody sees are not skinned. The others get vertices of their own, so each is drawn by itself.
void VisibleScene::add_skinned_objects(const Frame& frame, std::span<const CullVolume> volumes,
                                       const AssetStore::Reader& assets, std::vector<Problem>& problems) {
    skin_jobs_.clear();
    joints_.clear();
    skinned_vertex_count_ = 0;
    auto index = static_cast<std::uint32_t>(frame.objects().size());
    for (const SkinnedObject& skinned : frame.skinned_objects()) {
        const std::uint32_t object_index = index++;
        const Object& object = skinned.object;
        SceneItem item =
            look_up(object, object_index, assets, [&](ProblemKind kind) { count_problem(problems, kind, object.tag); });
        if (!item.is_drawn) {
            continue;
        }
        const Mesh* mesh = assets.mesh(object.mesh);
        const std::span<const math::Mat4> joints = frame.joints(skinned);
        if (!mesh->skin || joints.size() < mesh->skin->joint_bounds.size()) {
            count_problem(problems, ProblemKind::WrongJointCount, object.tag);
            continue;
        }
        const SurfaceTraits& surface = assets.materials().surface(assets.materials().slot(object.material));
        item.bounds = widened(transform_sphere(object.transform, posed_bounds(mesh->skin->joint_bounds, joints)),
                              surface.max_offset);
        if (!is_finite(item.bounds)) {
            count_problem(problems, ProblemKind::InvalidTransform, object.tag);
            continue;
        }
        if (!any_shows(volumes, item.bounds)) {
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
        items_.add_alone(item, geometry);
    }
}

// Whole regions first: what follows then only sees objects near what is shown.
void VisibleScene::add_static_groups(const Frame& frame, std::span<const CullVolume> volumes,
                                     const AssetStore::Reader& assets, std::vector<Problem>& problems,
                                     const ParallelFor& parallel_for) {
    near_regions_.clear();
    std::size_t item_count = 0;
    for (const StaticGroupId id : frame.static_groups()) {
        const StaticGroup* group = assets.static_group(id);
        if (group == nullptr) {
            count_problem(problems, ProblemKind::UnknownStaticGroup, 0);
            continue;
        }
        const auto list = static_cast<std::uint32_t>(instance_lists_.size());
        instance_lists_.push_back(group->instances_address);
        // Materials can change after the group was made, so its regions do not know.
        float max_offset = 0.0f;
        for (const std::uint32_t slot : group->material_slots) {
            max_offset = std::max(max_offset, assets.materials().surface(slot).max_offset);
        }
        for (const StaticRegion& region : group->regions) {
            if (any_shows(volumes, widened(region.bounds, max_offset))) {
                near_regions_.push_back(
                    {.group = group, .list = list, .objects = region.items, .first_item = item_count});
                item_count += region.items.count;
            }
        }
    }

    constexpr std::size_t k_range_size = 8; // some hundred objects
    const std::span<SceneItem> items = items_.add(item_count);
    const auto items_of = [&](const NearRegion& region) {
        return items.subspan(region.first_item, region.objects.count);
    };
    std::atomic<bool> has_problems = false;
    parallel_for(near_regions_.size(), k_range_size, [&](std::size_t begin, std::size_t end) {
        for (const NearRegion& region : std::span{near_regions_}.subspan(begin, end - begin)) {
            std::uint32_t object = region.objects.first;
            for (SceneItem& item : items_of(region)) {
                item = look_up(*region.group, object++, region.list, assets,
                               [&](ProblemKind) { has_problems.store(true, std::memory_order_relaxed); });
            }
        }
    });
    for (const NearRegion& region : near_regions_) {
        items_.find_batches(items_of(region), [&](const SceneItem& item) {
            return geometry_of(*assets.mesh(region.group->items[item.object].mesh), assets.geometry());
        });
        for (std::uint32_t i = 0; has_problems && i < region.objects.count; ++i) {
            const std::uint32_t object = region.objects.first + i;
            static_cast<void>(look_up(*region.group, object, region.list, assets, [&](ProblemKind kind) {
                count_problem(problems, kind, region.group->objects[object].tag);
            }));
        }
    }
}

void VisibleScene::make_draw_lists(const Frame& frame, std::span<const CullVolume> volumes,
                                   const AssetStore::Reader& assets, const ParallelFor& parallel_for) {
    draw_lists_.resize(std::max(draw_lists_.size(), volumes.size()));
    const std::span<DrawList> lists = std::span{draw_lists_}.first(volumes.size());
    const SceneItems& items = items_;
    parallel_for(lists.size(), 1, [&](std::size_t begin, std::size_t end) {
        for (std::size_t i = begin; i < end; ++i) {
            lists[i].cull(items.items(), volumes[i]);
        }
    });
    instances_.clear();
    for (const DrawList& list : lists) {
        list.place(items_, instances_);
    }
    instances_.make(parallel_for, [&](std::uint32_t index) {
        const std::size_t plain_count = frame.objects().size(); // skinned objects are numbered after the others
        const Object& object =
            index < plain_count ? frame.objects()[index] : frame.skinned_objects()[index - plain_count].object;
        return to_instance(object, assets.materials().slot(object.material));
    });
    parallel_for(lists.size(), 1, [&](std::size_t begin, std::size_t end) {
        for (std::size_t i = begin; i < end; ++i) {
            lists[i].build(items, volumes[i]);
        }
    });
}

} // namespace bytee::render::detail
