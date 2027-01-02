// The part of AssetStore that is about static groups.

#include "asset_store.hpp"
#include "mesh_data.hpp"
#include "table_is_full.hpp"

#include <algorithm>
#include <span>
#include <utility>
#include <vector>

namespace bytee::render::detail {

namespace {

static_assert(k_max_group_objects <= k_max_instances);

// Also names the materials the group uses, each once.
std::vector<GpuInstance> make_instances(StaticGroup& group) {
    std::vector<GpuInstance> instances;
    instances.reserve(group.items.size());
    group.material_slots.reserve(group.items.size());
    for (std::size_t i = 0; i < group.items.size(); ++i) {
        instances.push_back(to_instance(group.objects[i], group.items[i].material_slot));
        group.material_slots.push_back(group.items[i].material_slot);
    }
    std::ranges::sort(group.material_slots);
    const auto repeated = std::ranges::unique(group.material_slots);
    group.material_slots.erase(repeated.begin(), repeated.end());
    group.material_slots.shrink_to_fit();
    return instances;
}

} // namespace

core::Result<StaticGroupId> AssetStore::add_static_group(std::span<const Object> objects) {
    core::Result<std::vector<PlacedObject>> placed = place_objects(objects);
    if (!placed) {
        return std::move(placed).error();
    }
    StaticGroup group = make_static_group(std::move(*placed));
    core::Result<gpu::Buffer> buffer =
        device_.create_buffer({.size = objects.size() * sizeof(GpuInstance),
                               .usage = gpu::BufferUsage::Storage | gpu::BufferUsage::CopyDst,
                               .debug_name = "static instances"});
    if (!buffer) {
        return std::move(buffer).error();
    }
    group.instances = std::move(*buffer);
    group.instances_address = device_.info(group.instances).device_address;

    take_materials(group); // from here on: a failure must give them back
    const std::vector<GpuInstance> instances = make_instances(group);
    const core::Result<gpu::SyncPoint> uploaded =
        device_.upload(group.instances, 0, std::as_bytes(std::span{instances}));
    const std::scoped_lock lock{mutex_};
    const StaticGroupId id = uploaded ? static_groups_.insert(std::move(group)) : StaticGroupId{};
    if (id.is_valid()) {
        return id;
    }
    release_materials(group);
    if (!uploaded) {
        return uploaded.error();
    }
    return table_is_full("static group", "", static_groups_.capacity());
}

core::Result<std::vector<PlacedObject>> AssetStore::place_objects(std::span<const Object> objects) const {
    if (objects.empty() || objects.size() > k_max_group_objects) {
        return core::make_error(core::ErrorCode::InvalidArgument, "add_static_group: {} objects, not 1 to {}",
                                objects.size(), k_max_group_objects);
    }
    std::vector<PlacedObject> placed;
    placed.reserve(objects.size());
    const std::scoped_lock lock{mutex_};
    for (const Object& object : objects) {
        const Mesh* mesh = find_mesh(object.mesh);
        if (mesh == nullptr || !is_finite(object.transform)) {
            return core::make_error(core::ErrorCode::InvalidArgument,
                                    "add_static_group: object {} (tag {}) has no mesh or no finite transform",
                                    placed.size(), object.tag);
        }
        if (object.material.is_valid() && materials_.find(object.material) == nullptr) {
            return core::make_error(core::ErrorCode::InvalidArgument,
                                    "add_static_group: the material of object {} (tag {}) was removed", placed.size(),
                                    object.tag);
        }
        placed.push_back({.object = object, .bounds = transform_sphere(object.transform, mesh->bounds)});
    }
    return placed;
}

void AssetStore::take_materials(StaticGroup& group) {
    const std::scoped_lock lock{mutex_};
    for (std::size_t i = 0; i < group.items.size(); ++i) {
        const std::uint32_t slot = materials_.slot(group.objects[i].material);
        materials_.add_static_user(slot);
        group.items[i].material_slot = slot;
    }
}

void AssetStore::release_materials(const StaticGroup& group) {
    for (const StaticItem& item : group.items) {
        materials_.remove_static_user(item.material_slot);
    }
}

void AssetStore::remove(StaticGroupId group) {
    const std::scoped_lock lock{mutex_};
    if (StaticGroup* found = static_groups_.try_get(group)) {
        release_materials(*found);
        retired_buffers_.push(std::move(found->instances), draw_count_);
        static_groups_.remove(group);
    }
}

} // namespace bytee::render::detail
