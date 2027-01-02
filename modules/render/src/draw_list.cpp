#include "draw_list.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <utility>

namespace bytee::render::detail {

namespace {

// Writes the places of the items that pass `test` to `found`, which is large enough, and returns how many do.
template <std::predicate<const SceneItem&> Test_>
std::uint32_t find_items(std::span<const SceneItem> items, std::span<std::uint32_t> found, const Test_& test) {
    // Tests a block at a time, which the compiler turns into tests of several items at once. Then always writes and
    // only sometimes keeps: there is nothing for the processor to guess.
    constexpr std::size_t k_block_size = 64;
    std::array<std::uint32_t, k_block_size> passed{};
    std::uint32_t count = 0;
    for (std::size_t first = 0; first < items.size(); first += k_block_size) {
        const std::span<const SceneItem> block = items.subspan(first, std::min(k_block_size, items.size() - first));
        for (std::size_t i = 0; i < block.size(); ++i) {
            passed[i] = test(block[i]) ? 1u : 0u;
        }
        for (std::size_t i = 0; i < block.size(); ++i) {
            found[count] = static_cast<std::uint32_t>(first + i);
            count += passed[i];
        }
    }
    return count;
}

} // namespace

void find_around(std::span<const SceneItem> items, const Sphere& sphere, std::vector<std::uint32_t>& found) {
    found.resize(items.size());
    found.resize(find_items(items, found, [&sphere](const SceneItem& item) {
        const math::Vec3 offset = item.bounds.center - sphere.center;
        const float reach = item.bounds.radius + sphere.radius;
        return both(math::dot(offset, offset) <= reach * reach, item.is_drawn);
    }));
}

void DrawList::reserve(std::size_t item_count) {
    if (visible_items_.size() < item_count) {
        visible_items_.resize(item_count);
        visible_instances_.resize(item_count);
    }
}

void DrawList::cull(std::span<const SceneItem> items, const CullVolume& volume) {
    reserve(items.size());
    volume_ = volume;
    visible_count_ = find_items(items, visible_items_, [&volume](const SceneItem& item) {
        return both(test_sphere(volume, item.bounds).visible(), item.is_drawn);
    });
}

void DrawList::cull(std::span<const SceneItem> items, std::span<const std::uint32_t> candidates,
                    const CullVolume& volume) {
    reserve(candidates.size());
    volume_ = volume;
    visible_count_ = 0;
    for (const std::uint32_t candidate : candidates) {
        visible_items_[visible_count_] = candidate;
        visible_count_ += test_sphere(volume, items[candidate].bounds).visible() ? 1u : 0u;
    }
}

void DrawList::place(SceneItems& scene, InstanceList& instances) const {
    for (const std::uint32_t index : std::span{visible_items_}.first(visible_count_)) {
        SceneItem& item = scene.items()[index];
        if (volume_.shows_transparent || !scene.is_transparent(item)) {
            instances.place(item);
        }
    }
}

void DrawList::build(const SceneItems& scene) {
    make_solid_draws(scene);
    for (const std::uint32_t index : std::span{visible_items_}.first(visible_count_)) {
        const SceneItem& item = scene.items()[index];
        if (!scene.is_transparent(item)) {
            visible_instances_[next_place_[item.batch]++] = *item.instance;
        }
    }
    make_transparent_draws(scene);
    std::uint32_t place = instance_count_ - static_cast<std::uint32_t>(transparent_items_.size());
    for (const TransparentItem& transparent : transparent_items_) {
        visible_instances_[place++] = *scene.items()[transparent.item].instance;
    }
}

void DrawList::make_solid_draws(const SceneItems& scene) {
    next_place_.assign(scene.batches().size(), 0);
    transparent_items_.clear();
    for (const std::uint32_t index : std::span{visible_items_}.first(visible_count_)) {
        const SceneItem& item = scene.items()[index];
        if (!scene.is_transparent(item)) {
            ++next_place_[item.batch];
        } else if (volume_.shows_transparent) {
            transparent_items_.push_back(
                {.depth = math::dot(item.bounds.center - volume_.origin, volume_.forward), .item = index});
        }
    }
    draws_.clear();
    instance_count_ = 0;
    for (const std::uint32_t batch : scene.draw_order()) {
        const std::uint32_t count = std::exchange(next_place_[batch], instance_count_);
        add_draw(scene.batches()[batch], count);
    }
    solid_draw_count_ = static_cast<std::uint32_t>(draws_.size());
}

void DrawList::make_transparent_draws(const SceneItems& scene) {
    std::ranges::sort(transparent_items_, [](const TransparentItem& a, const TransparentItem& b) {
        return a.depth != b.depth ? a.depth > b.depth : a.item < b.item;
    });
    for (std::size_t first = 0; first < transparent_items_.size();) {
        const std::uint32_t batch = scene.items()[transparent_items_[first].item].batch;
        std::size_t end = first + 1;
        while (end < transparent_items_.size() && scene.items()[transparent_items_[end].item].batch == batch) {
            ++end;
        }
        add_draw(scene.batches()[batch], static_cast<std::uint32_t>(end - first));
        first = end;
    }
}

void DrawList::add_draw(const Batch& batch, std::uint32_t instance_count) {
    if (instance_count > 0) {
        draws_.push_back({.geometry = batch.geometry,
                          .variant = batch.variant,
                          .first_instance = instance_count_,
                          .instance_count = instance_count});
        instance_count_ += instance_count;
    }
}

ViewReport DrawList::report() const noexcept {
    ViewReport report{.objects = instance_count_, .draw_calls = static_cast<std::uint32_t>(draws_.size())};
    for (const MeshDraw& draw : draws_) {
        report.triangles += std::uint64_t{draw.geometry.index_count / 3} * draw.instance_count;
    }
    return report;
}

} // namespace bytee::render::detail
