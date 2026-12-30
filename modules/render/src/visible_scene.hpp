#pragma once

#include "asset_store.hpp"
#include "culling.hpp"
#include "draw_list.hpp"
#include "scene_items.hpp"
#include "skinning.hpp"

#include <bytee/render/frame.hpp>
#include <bytee/render/report.hpp>

#include <cstdint>
#include <span>
#include <vector>

namespace bytee::render::detail {

// What the pictures and shadow maps of a frame show, found out from its objects, and what the GPU needs to know to draw
// it.
class VisibleScene {
private:
    SceneItems items_;
    InstanceList instances_;
    std::vector<std::uint64_t> instance_lists_; // device addresses; the first is the frame's own list
    std::vector<DrawList> draw_lists_;          // one per volume; only grows
    std::vector<SkinJob> skin_jobs_;
    std::vector<GpuJoint> joints_;
    std::uint32_t skinned_vertex_count_ = 0;

public:
    // Afterwards draw_lists()[i] is what volumes[i] shows.
    void find(const Frame& frame, std::span<const CullVolume> volumes, const AssetStore::Reader& assets,
              std::vector<Problem>& problems);

    [[nodiscard]] std::span<const DrawList> draw_lists() const noexcept { return draw_lists_; }
    [[nodiscard]] std::span<const GpuInstance> instances() const noexcept { return instances_.instances(); }
    // The first entry, the address of instances(), is for the caller to fill in.
    [[nodiscard]] std::span<std::uint64_t> instance_lists() noexcept { return instance_lists_; }
    [[nodiscard]] std::span<const SkinJob> skin_jobs() const noexcept { return skin_jobs_; }
    [[nodiscard]] std::span<const GpuJoint> joints() const noexcept { return joints_; }
    [[nodiscard]] std::uint32_t skinned_vertex_count() const noexcept { return skinned_vertex_count_; }

private:
    void collect_objects(std::span<const Object> objects, const AssetStore::Reader& assets,
                         std::vector<Problem>& problems);
    void collect_skinned_objects(const Frame& frame, std::span<const CullVolume> volumes,
                                 const AssetStore::Reader& assets, std::vector<Problem>& problems);
    void collect_static_group(const StaticGroup& group, std::span<const CullVolume> volumes,
                              const AssetStore::Reader& assets, std::vector<Problem>& problems);
};

} // namespace bytee::render::detail
