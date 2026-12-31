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

// What one view shows: a list of instances and the draws that take ranges of it. First everything solid, a draw for
// each mesh. Then what is transparent, from the farthest to the nearest: a draw for each run of objects of the same
// mesh.
class DrawList {
private:
    std::vector<std::uint32_t> visible_items_; // only grows; the first visible_count_ count
    std::vector<std::uint32_t> visible_instances_;
    std::vector<std::uint32_t> next_place_; // per batch
    std::vector<MeshDraw> draws_;
    std::uint32_t visible_count_ = 0;
    std::uint32_t solid_draw_count_ = 0;
    std::uint32_t instance_count_ = 0;

    struct TransparentItem {
        float depth = 0.0f;
        std::uint32_t item = 0;
    };
    std::vector<TransparentItem> transparent_items_;

public:
    // Keeps the items inside `volume`. Tests every item: linear, and always the same work.
    void cull(std::span<const SceneItem> items, const CullVolume& volume);

    // Sorts what is left by batch (counting, so linear too) and adds its instances to `instances`. `volume`: as culled.
    template <class Function_>
        requires std::is_invocable_r_v<GpuInstance, Function_&, std::uint32_t>
    void build(SceneItems& scene, const CullVolume& volume, InstanceList& instances, Function_ to_instance) {
        make_solid_draws(scene, volume);
        for (const std::uint32_t index : std::span{visible_items_}.first(visible_count_)) {
            SceneItem& item = scene.items()[index];
            if (!scene.is_transparent(item)) {
                visible_instances_[next_place_[item.batch]++] = instances.place(item, to_instance);
            }
        }
        make_transparent_draws(scene);
        std::uint32_t place = instance_count_ - static_cast<std::uint32_t>(transparent_items_.size());
        for (const TransparentItem& transparent : transparent_items_) {
            visible_instances_[place++] = instances.place(scene.items()[transparent.item], to_instance);
        }
    }

    [[nodiscard]] std::span<const std::uint32_t> visible_instances() const noexcept {
        return std::span{visible_instances_}.first(instance_count_);
    }
    [[nodiscard]] std::span<const MeshDraw> draws() const noexcept { return draws_; }
    [[nodiscard]] std::span<const MeshDraw> solid_draws() const noexcept { return draws().first(solid_draw_count_); }
    [[nodiscard]] std::span<const MeshDraw> transparent_draws() const noexcept {
        return draws().subspan(solid_draw_count_);
    }
    [[nodiscard]] ViewReport report() const noexcept;

private:
    // Gives each batch its part of visible_instances_, too, and collects what is transparent.
    void make_solid_draws(const SceneItems& scene, const CullVolume& volume);
    void make_transparent_draws(const SceneItems& scene);
    void add_draw(const Batch& batch, std::uint32_t instance_count); // of the next instances
};

} // namespace bytee::render::detail
