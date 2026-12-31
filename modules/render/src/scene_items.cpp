#include "scene_items.hpp"

#include <algorithm>
#include <tuple>
#include <utility>

namespace bytee::render::detail {

void SceneItems::begin_frame(std::size_t object_count) {
    item_count_ = 0;
    if (items_.size() < object_count) {
        items_.resize(object_count);
    }
    batches_.clear();
    ++frame_;
}

std::span<SceneItem> SceneItems::add(std::size_t count) {
    const std::size_t first = std::exchange(item_count_, item_count_ + count);
    if (items_.size() < item_count_) {
        items_.resize(std::max(item_count_, items_.size() * 2));
    }
    return std::span{items_}.subspan(first, count);
}

void SceneItems::finish() {
    draw_order_.clear();
    for (std::uint32_t batch = 0; batch < batches_.size(); ++batch) {
        draw_order_.push_back(batch);
    }
    std::ranges::sort(draw_order_, {}, [this](std::uint32_t batch) {
        const MeshGeometry& geometry = batches_[batch].geometry;
        return std::tuple{batches_[batch].variant.index(), !geometry.vertices.has_value(), geometry.page, batch};
    });
}

} // namespace bytee::render::detail
