#pragma once

#include "gpu_types.hpp"
#include "scene_items.hpp"

#include <bytee/render/parallel_for.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>
#include <vector>

namespace bytee::render::detail {

// The frame's own instances that some view shows, each once however many views show it. First all get their places,
// then they are made, on several threads.
class InstanceList {
private:
    std::vector<std::uint32_t> objects_; // by place
    std::vector<GpuInstance> instances_;

public:
    void clear() noexcept { objects_.clear(); }
    // Gives the item a place, unless it has one: from another view, or as a static object.
    void place(SceneItem& item) {
        if (!item.instance) {
            item.instance = instance_ref(k_frame_instances, static_cast<std::uint32_t>(objects_.size()));
            objects_.push_back(item.object);
        }
    }
    template <class Function_>
        requires std::is_invocable_r_v<GpuInstance, const Function_&, std::uint32_t>
    void make(const ParallelFor& parallel_for, const Function_& to_instance) {
        constexpr std::size_t k_range_size = 1024;
        instances_.resize(objects_.size());
        parallel_for(objects_.size(), k_range_size, [&](std::size_t begin, std::size_t end) {
            for (std::size_t i = begin; i < end; ++i) {
                instances_[i] = to_instance(objects_[i]);
            }
        });
    }
    [[nodiscard]] std::span<const GpuInstance> instances() const noexcept { return instances_; }
};

} // namespace bytee::render::detail
