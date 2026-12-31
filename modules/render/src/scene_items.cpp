#include "scene_items.hpp"

#include <algorithm>
#include <tuple>

namespace bytee::render::detail {

void SceneItems::begin_frame(std::size_t object_count) {
    items_.clear();
    items_.reserve(object_count);
    batches_.clear();
    ++frame_;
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
