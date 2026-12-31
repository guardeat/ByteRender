#pragma once

#include "mesh_draw.hpp"

#include <bytee/render/bounds.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <type_traits>
#include <vector>

namespace bytee::render::detail {

// An object once its ids are looked up: all that culling and sorting need, for any number of views.
struct SceneItem {
    Sphere bounds;            // in the world
    std::uint32_t batch = 0;  // set by SceneItems
    std::uint32_t object = 0; // in the frame, or in its static group
    // Where the GPU finds it (instance_ref()). Static objects are there already, others are sent once a view shows
    // them.
    std::optional<std::uint32_t> instance;
};

// Objects that are drawn with one command.
struct Batch {
    MeshGeometry geometry;
    MeshVariant variant;
};

// The objects of a frame, and which of them can be drawn together.
class SceneItems {
private:
    // Which batch a mesh and variant got, and in which frame: older entries are void without being cleared.
    struct BatchEntry {
        std::uint64_t frame = 0;
        std::uint32_t batch = 0;
    };

    std::vector<SceneItem> items_;
    std::vector<Batch> batches_;
    std::vector<std::uint32_t> draw_order_;
    std::vector<BatchEntry> batch_of_mesh_;
    std::uint64_t frame_ = 0;

public:
    void begin_frame(std::size_t object_count);
    // `mesh_slot`: a small number that only this mesh has. `geometry()` is asked once per batch, not per object.
    template <class Function_>
        requires std::is_invocable_r_v<MeshGeometry, Function_&>
    void add(SceneItem item, std::uint32_t mesh_slot, MeshVariant variant, Function_ geometry) {
        BatchEntry& entry = batch_entry(mesh_slot, variant);
        if (entry.frame != frame_) {
            entry = {.frame = frame_, .batch = add_batch({.geometry = geometry(), .variant = variant})};
        }
        item.batch = entry.batch;
        items_.push_back(item);
    }
    // An object with vertices of its own: nothing else is drawn with it.
    void add_alone(SceneItem item, MeshVariant variant, const MeshGeometry& geometry) {
        item.batch = add_batch({.geometry = geometry, .variant = variant});
        items_.push_back(item);
    }
    void finish(); // sorts the batches: few changes of pipeline, then of buffers

    [[nodiscard]] std::span<SceneItem> items() noexcept { return items_; }
    [[nodiscard]] std::span<const SceneItem> items() const noexcept { return items_; }
    [[nodiscard]] std::span<const Batch> batches() const noexcept { return batches_; }
    [[nodiscard]] bool is_transparent(const SceneItem& item) const noexcept {
        return batches_[item.batch].variant.alpha == AlphaMode::Transparent;
    }
    [[nodiscard]] std::span<const std::uint32_t> draw_order() const noexcept { return draw_order_; } // batches

private:
    std::uint32_t add_batch(const Batch& batch) {
        batches_.push_back(batch);
        return static_cast<std::uint32_t>(batches_.size() - 1);
    }
    [[nodiscard]] BatchEntry& batch_entry(std::uint32_t mesh_slot, MeshVariant variant) {
        const std::size_t key = std::size_t{mesh_slot} * k_mesh_variant_count + variant.index();
        if (batch_of_mesh_.size() <= key) {
            batch_of_mesh_.resize(std::max(key + 1, batch_of_mesh_.size() * 2));
        }
        return batch_of_mesh_[key];
    }
};

} // namespace bytee::render::detail
