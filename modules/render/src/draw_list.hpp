#pragma once

#include "culling.hpp"
#include "instance_list.hpp"
#include "mesh_draw.hpp"
#include "scene_items.hpp"

#include <bytee/render/report.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace bytee::render::detail {

// The places of the items that are drawn and touch `sphere`.
void find_around(std::span<const SceneItem> items, const Sphere& sphere, std::vector<std::uint32_t>& found);

// What one view shows: a list of instances and the draws that take ranges of it. First everything solid, a draw for
// each mesh. Then what is transparent, from the farthest to the nearest: a draw for each run of objects of the same
// mesh.
class DrawList {
private:
    std::vector<std::uint32_t> visible_items_; // only grows; the first visible_count_ count
    std::vector<std::uint32_t> visible_instances_;
    std::vector<std::uint32_t> next_place_; // per batch
    std::vector<MeshDraw> draws_;
    CullVolume volume_; // of the last cull()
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
    // Only asks `candidates`, which find_around() found.
    void cull(std::span<const SceneItem> items, std::span<const std::uint32_t> candidates, const CullVolume& volume);

    // Gives what is left a place among the instances: for one list after the other.
    void place(SceneItems& scene, InstanceList& instances) const;
    // Sorts it by batch (counting, so linear too).
    void build(const SceneItems& scene);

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
    void reserve(std::size_t item_count);
    // Gives each batch its part of visible_instances_, too, and collects what is transparent.
    void make_solid_draws(const SceneItems& scene);
    void make_transparent_draws(const SceneItems& scene);
    void add_draw(const Batch& batch, std::uint32_t instance_count); // of the next instances
};

} // namespace bytee::render::detail
