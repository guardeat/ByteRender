// The part of AssetStore that is about static groups.

#include "asset_store.hpp"
#include "mesh_data.hpp"

#include <algorithm>
#include <span>
#include <utility>
#include <vector>

namespace bytee::render::detail {

core::Result<StaticGroupId> AssetStore::add_static_group(std::span<const Object> objects) {
    core::Result<StaticGroup> group = prepare_static_group(objects);
    if (!group) {
        return std::move(group).error();
    }
    core::Result<gpu::Buffer> buffer =
        device_.create_buffer({.size = objects.size() * sizeof(GpuInstance),
                               .usage = gpu::BufferUsage::Storage | gpu::BufferUsage::CopyDst,
                               .debug_name = "static instances"});
    if (!buffer) {
        return std::move(buffer).error();
    }
    group->instances = std::move(*buffer);
    group->instances_address = device_.info(group->instances).device_address;

    // From here on the materials' slots are spoken for: they are written into the instances.
    std::vector<GpuInstance> instances;
    instances.reserve(objects.size());
    {
        const std::scoped_lock lock{mutex_};
        for (std::size_t i = 0; i < group->items.size(); ++i) {
            const std::uint32_t slot = materials_.slot(group->objects[i].material);
            materials_.add_static_user(slot);
            group->items[i].material_slot = slot;
            instances.push_back(to_instance(group->objects[i], slot));
        }
    }
    for (const StaticItem& item : group->items) {
        group->material_slots.push_back(item.material_slot);
    }
    std::ranges::sort(group->material_slots);
    const auto repeated = std::ranges::unique(group->material_slots);
    group->material_slots.erase(repeated.begin(), repeated.end());

    const core::Result<gpu::SyncPoint> uploaded =
        device_.upload(group->instances, 0, std::as_bytes(std::span{instances}));
    const std::scoped_lock lock{mutex_};
    const StaticGroupId id = uploaded ? static_groups_.insert(std::move(*group)) : StaticGroupId{};
    if (id.is_valid()) {
        return id;
    }
    release_materials(group->items);
    if (!uploaded) {
        return uploaded.error();
    }
    return core::make_error(core::ErrorCode::LimitExceeded, "add_static_group: there are already {} static groups",
                            static_groups_.capacity());
}

core::Result<StaticGroup> AssetStore::prepare_static_group(std::span<const Object> objects) const {
    if (objects.empty() || objects.size() > k_max_instances) {
        return core::make_error(core::ErrorCode::InvalidArgument, "add_static_group: {} objects, not 1 to {}",
                                objects.size(), k_max_instances);
    }
    const std::scoped_lock lock{mutex_};
    for (std::size_t i = 0; i < objects.size(); ++i) {
        if (find_mesh(objects[i].mesh) == nullptr || !is_finite(objects[i].transform)) {
            return core::make_error(core::ErrorCode::InvalidArgument,
                                    "add_static_group: object {} (tag {}) has no mesh or no finite transform", i,
                                    objects[i].tag);
        }
    }
    const auto bounds_of = [this](const Object& object) {
        return transform_sphere(object.transform, find_mesh(object.mesh)->bounds);
    };
    StaticGroup group;
    group.objects.assign(objects.begin(), objects.end());
    group.regions = divide_into_regions(group.objects, bounds_of);
    group.items.reserve(objects.size());
    for (const Object& object : group.objects) {
        group.items.push_back(
            {.bounds = bounds_of(object), .mesh = object.mesh, .mirrored = is_mirrored(object.transform)});
    }
    return group;
}

void AssetStore::release_materials(std::span<const StaticItem> items) {
    for (const StaticItem& item : items) {
        materials_.remove_static_user(item.material_slot);
    }
}

void AssetStore::remove(StaticGroupId group) {
    const std::scoped_lock lock{mutex_};
    if (StaticGroup* found = static_groups_.try_get(group)) {
        release_materials(found->items);
        retired_buffers_.push(std::move(found->instances), draw_count_);
        static_groups_.remove(group);
    }
}

} // namespace bytee::render::detail
