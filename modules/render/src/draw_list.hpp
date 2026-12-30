#pragma once

#include "culling.hpp"
#include "gpu_types.hpp"
#include "mesh_draw.hpp"
#include "scene_items.hpp"

#include <bytee/render/report.hpp>

#include <cstdint>
#include <span>
#include <type_traits>
#include <vector>

namespace bytee::render::detail {

// The frame's own instances that some view shows, each once however many views show it.
class InstanceList {
private:
    std::vector<GpuInstance> instances_;

public:
    void clear() noexcept { instances_.clear(); }
    // The item's place in the list; the first call adds it. `to_instance(object)` is called then.
    template <class Function_>
        requires std::is_invocable_r_v<GpuInstance, Function_&, std::uint32_t>
    [[nodiscard]] std::uint32_t place(SceneItem& item, Function_& to_instance) {
        if (!item.instance) {
            item.instance = instance_ref(k_frame_instances, static_cast<std::uint32_t>(instances_.size()));
            instances_.push_back(to_instance(item.object));
        }
        return *item.instance;
    }
    [[nodiscard]] std::span<const GpuInstance> instances() const noexcept { return instances_; }
};

// What one view shows: a list of instances, those of each mesh next to each other, and a draw for each mesh.
class DrawList {
private:
    std::vector<std::uint32_t> visible_items_; // only grows; the first visible_count_ count
    std::vector<std::uint32_t> visible_instances_;
    std::vector<std::uint32_t> next_place_; // per batch
    std::vector<MeshDraw> draws_;
    std::uint32_t visible_count_ = 0;

public:
    // Keeps the items inside `volume`. Tests every item: linear, and always the same work.
    void cull(std::span<const SceneItem> items, const CullVolume& volume);

    // Sorts what is left by batch (counting, so linear too) and adds its instances to `instances`.
    template <class Function_>
        requires std::is_invocable_r_v<GpuInstance, Function_&, std::uint32_t>
    void build(SceneItems& scene, InstanceList& instances, Function_ to_instance) {
        make_draws(scene);
        for (const std::uint32_t index : std::span{visible_items_}.first(visible_count_)) {
            SceneItem& item = scene.items()[index];
            visible_instances_[next_place_[item.batch]++] = instances.place(item, to_instance);
        }
    }

    [[nodiscard]] std::span<const std::uint32_t> visible_instances() const noexcept {
        return std::span{visible_instances_}.first(visible_count_);
    }
    [[nodiscard]] std::span<const MeshDraw> draws() const noexcept { return draws_; }
    [[nodiscard]] ViewReport report() const noexcept;

private:
    void make_draws(const SceneItems& scene); // and gives each batch its part of visible_instances_
};

} // namespace bytee::render::detail
