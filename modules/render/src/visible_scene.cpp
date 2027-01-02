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

// Whether it is large enough to be seen is not asked: that is for single objects.
bool any_reaches(std::span<const CullVolume> volumes, const Sphere& bounds) noexcept {
    return std::ranges::any_of(volumes, [&bounds](const CullVolume& volume) {
        const SphereTest test = test_sphere(volume, bounds);
        return test.in_front && test.in_view;
    });
}

} // namespace

void VisibleScene::find(const Frame& frame, const Volumes& volumes, const AssetStore::Reader& assets,
                        std::vector<Problem>& problems, const ParallelFor& parallel_for) {
    items_.begin_frame();
    instance_lists_.assign(1, 0);
    add_objects(frame.objects(), assets, problems, parallel_for);
    add_skinned_objects(frame, volumes.all(), assets, problems);
    const std::size_t near_item_count = find_near_regions(frame, volumes.all(), assets, problems);
    add_near_regions(near_item_count, assets, problems, parallel_for);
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
        const bool is_visible = std::ranges::any_of(
            volumes, [&item](const CullVolume& volume) { return test_sphere(volume, item.bounds).visible(); });
        if (is_visible) {
            items_.add_alone(item, add_skin_job(*mesh, joints, assets.geometry()));
        }
    }
}

MeshGeometry VisibleScene::add_skin_job(const Mesh& mesh, std::span<const math::Mat4> joints,
                                        const GeometryStore& store) {
    MeshGeometry geometry = geometry_of(mesh, store);
    const std::uint64_t first_vertex = geometry.first_vertex;
    skin_jobs_.push_back({.positions = geometry.vertices->positions + first_vertex * sizeof(math::Vec3),
                          .attributes = geometry.vertices->attributes + first_vertex * sizeof(GpuVertexAttributes),
                          .skin = mesh.skin->address,
                          .vertex_count = mesh.geometry.vertices.count,
                          .first_joint = static_cast<std::uint32_t>(joints_.size()),
                          .first_output = skinned_vertex_count_});
    for (const math::Mat4& joint : joints) {
        joints_.push_back(to_gpu(joint));
    }
    geometry.vertices.reset(); // the skinned ones
    geometry.first_vertex = skinned_vertex_count_;
    skinned_vertex_count_ += mesh.geometry.vertices.count;
    return geometry;
}

// Whole regions first: what follows then only sees objects near what is shown. Returns how many.
std::size_t VisibleScene::find_near_regions(const Frame& frame, std::span<const CullVolume> volumes,
                                            const AssetStore::Reader& assets, std::vector<Problem>& problems) {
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
            if (any_reaches(volumes, widened(region.bounds, max_offset))) {
                near_regions_.push_back(
                    {.group = group, .list = list, .objects = region.items, .first_item = item_count});
                item_count += region.items.count;
            }
        }
    }
    return item_count;
}

void VisibleScene::add_near_regions(std::size_t item_count, const AssetStore::Reader& assets,
                                    std::vector<Problem>& problems, const ParallelFor& parallel_for) {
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
    }
    if (!has_problems) {
        return;
    }
    for (const NearRegion& region : near_regions_) {
        for (std::uint32_t i = 0; i < region.objects.count; ++i) {
            const std::uint32_t object = region.objects.first + i;
            static_cast<void>(look_up(*region.group, object, region.list, assets, [&](ProblemKind kind) {
                count_problem(problems, kind, region.group->objects[object].tag);
            }));
        }
    }
}

void VisibleScene::make_draw_lists(const Frame& frame, const Volumes& volumes, const AssetStore::Reader& assets,
                                   const ParallelFor& parallel_for) {
    draw_lists_.resize(std::max(draw_lists_.size(), volumes.all().size()));
    nearby_.resize(std::max(nearby_.size(), volumes.groups().size()));
    const std::span<DrawList> lists = std::span{draw_lists_}.first(volumes.all().size());
    const SceneItems& items = items_;
    parallel_for(volumes.groups().size(), 1, [&](std::size_t begin, std::size_t end) {
        for (std::size_t i = begin; i < end; ++i) {
            const VolumeGroup& group = volumes.groups()[i];
            if (group.around) {
                find_around(items.items(), *group.around, nearby_[i]);
            }
            for (std::uint32_t volume = group.first; volume < group.first + group.count; ++volume) {
                if (group.around) {
                    lists[volume].cull(items.items(), nearby_[i], volumes.all()[volume]);
                } else {
                    lists[volume].cull(items.items(), volumes.all()[volume]);
                }
            }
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
            lists[i].build(items);
        }
    });
}

} // namespace bytee::render::detail
