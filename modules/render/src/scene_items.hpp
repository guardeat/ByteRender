#pragma once

#include "mesh_draw.hpp"

#include <bytee/render/bounds.hpp>
#include <bytee/render/surface.hpp>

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
    std::uint32_t batch = 0;  // its batch_key() until SceneItems::find_batches() has replaced it
    std::uint32_t object = 0; // in the frame, or in its static group
    // Where the GPU finds it (instance_ref()). Static objects are there already, others are sent once a view shows
    // them.
    std::optional<std::uint32_t> instance;
    bool is_drawn = false; // no: there is something wrong with it, or it is fully transparent
};

inline constexpr std::uint32_t k_mesh_slot_bits = 22;

// `mesh_slot`: a small number that only this mesh has.
[[nodiscard]] constexpr std::uint32_t batch_key(std::uint32_t mesh_slot, MeshVariant variant) noexcept {
    return static_cast<std::uint32_t>(variant.index() << k_mesh_slot_bits) | mesh_slot;
}
static_assert((k_max_surfaces + 1) * k_variants_per_surface <= 1u << (32 - k_mesh_slot_bits));

[[nodiscard]] constexpr MeshVariant variant_of_key(std::uint32_t key) noexcept {
    return variant_at(key >> k_mesh_slot_bits);
}

// Objects that are drawn with one command.
struct Batch {
    MeshGeometry geometry;
    MeshVariant variant;
};

// The objects of a frame, and which of them can be drawn together.
class SceneItems {
private:
    // Which batch a key got, and in which frame: older entries are void without being cleared.
    struct BatchEntry {
        std::uint64_t frame = 0;
        std::uint32_t batch = 0;
    };

    std::vector<SceneItem> items_; // only grows; the first item_count_ count
    std::size_t item_count_ = 0;
    std::vector<Batch> batches_;
    std::vector<std::uint32_t> draw_order_;
    std::vector<std::vector<BatchEntry>> batch_entries_; // by variant, then by mesh
    std::uint64_t frame_ = 0;

public:
    void begin_frame(std::size_t object_count); // of all that can be added
    // Items for the caller to write, all of them and on any threads, before find_batches().
    [[nodiscard]] std::span<SceneItem> add(std::size_t count);
    // `geometry_of(item)` is asked once per batch, not per item.
    template <class Function_>
        requires std::is_invocable_r_v<MeshGeometry, const Function_&, const SceneItem&>
    void find_batches(std::span<SceneItem> items, const Function_& geometry_of) {
        for (SceneItem& item : items) {
            if (!item.is_drawn) {
                continue;
            }
            BatchEntry& entry = batch_entry(item.batch);
            if (entry.frame != frame_) {
                const Batch batch{.geometry = geometry_of(item), .variant = variant_of_key(item.batch)};
                entry = {.frame = frame_, .batch = add_batch(batch)};
            }
            item.batch = entry.batch;
        }
    }
    // An object with vertices of its own: nothing else is drawn with it.
    void add_alone(SceneItem item, const MeshGeometry& geometry) {
        item.batch = add_batch({.geometry = geometry, .variant = variant_of_key(item.batch)});
        add(1)[0] = item;
    }
    void finish(); // sorts the batches: few changes of pipeline, then of buffers

    [[nodiscard]] std::span<SceneItem> items() noexcept { return std::span{items_}.first(item_count_); }
    [[nodiscard]] std::span<const SceneItem> items() const noexcept { return std::span{items_}.first(item_count_); }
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
    [[nodiscard]] BatchEntry& batch_entry(std::uint32_t key) {
        const std::size_t variant = key >> k_mesh_slot_bits;
        const std::size_t mesh_slot = key & ((1u << k_mesh_slot_bits) - 1);
        if (batch_entries_.size() <= variant) {
            batch_entries_.resize(variant + 1);
        }
        std::vector<BatchEntry>& entries = batch_entries_[variant];
        if (entries.size() <= mesh_slot) {
            entries.resize(std::max(mesh_slot + 1, entries.size() * 2));
        }
        return entries[mesh_slot];
    }
};

} // namespace bytee::render::detail
