#include "draw_list.hpp"

#include <utility>

namespace bytee::render::detail {

void DrawList::cull(std::span<const SceneItem> items, const CullVolume& volume) {
    if (visible_items_.size() < items.size()) {
        visible_items_.resize(items.size());
        visible_instances_.resize(items.size());
    }
    // Always writes and only sometimes keeps: there is nothing for the processor to guess.
    std::uint32_t count = 0;
    for (std::uint32_t index = 0; index < items.size(); ++index) {
        visible_items_[count] = index;
        count += test_sphere(volume, items[index].bounds).visible() ? 1u : 0u;
    }
    visible_count_ = count;
}

void DrawList::make_draws(const SceneItems& scene) {
    next_place_.assign(scene.batches().size(), 0);
    for (const std::uint32_t index : std::span{visible_items_}.first(visible_count_)) {
        ++next_place_[scene.items()[index].batch];
    }
    draws_.clear();
    std::uint32_t first = 0;
    for (const std::uint32_t batch : scene.draw_order()) {
        const std::uint32_t count = std::exchange(next_place_[batch], first);
        if (count > 0) {
            draws_.push_back({.geometry = scene.batches()[batch].geometry,
                              .variant = scene.batches()[batch].variant,
                              .first_instance = first,
                              .instance_count = count});
        }
        first += count;
    }
}

ViewReport DrawList::report() const noexcept {
    ViewReport report{.objects = visible_count_, .draw_calls = static_cast<std::uint32_t>(draws_.size())};
    for (const MeshDraw& draw : draws_) {
        report.triangles += std::uint64_t{draw.geometry.index_count / 3} * draw.instance_count;
    }
    return report;
}

} // namespace bytee::render::detail
