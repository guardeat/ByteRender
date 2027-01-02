#pragma once

#include "asset_store.hpp"
#include "culling.hpp"
#include "draw_list.hpp"
#include "scene_items.hpp"
#include "skinning.hpp"
#include "volumes.hpp"

#include <bytee/render/frame.hpp>
#include <bytee/render/parallel_for.hpp>
#include <bytee/render/report.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace bytee::render::detail {

// What the pictures and shadow maps of a frame show, found out from its objects, and what the GPU needs to know to draw
// it.
class VisibleScene {
private:
    // Objects of a static group that some view may show.
    struct NearRegion {
        const StaticGroup* group = nullptr;
        std::uint32_t list = 0;     // of instances
        Range objects;              // of the group
        std::size_t first_item = 0; // among those of all near regions
    };

    std::vector<NearRegion> near_regions_;
    SceneItems items_;
    InstanceList instances_;
    std::vector<std::uint64_t> instance_lists_;      // device addresses; the first is the frame's own list
    std::vector<std::vector<std::uint32_t>> nearby_; // one per group of volumes: items around it; only grows
    std::vector<DrawList> draw_lists_;               // one per volume; only grows
    std::vector<SkinJob> skin_jobs_;
    std::vector<GpuJoint> joints_;
    std::uint32_t skinned_vertex_count_ = 0;

public:
    // Afterwards draw_lists()[i] is what volumes.all()[i] shows.
    void find(const Frame& frame, const Volumes& volumes, const AssetStore::Reader& assets,
              std::vector<Problem>& problems, const ParallelFor& parallel_for);

    [[nodiscard]] std::span<const DrawList> draw_lists() const noexcept { return draw_lists_; }
    [[nodiscard]] std::span<const GpuInstance> instances() const noexcept { return instances_.instances(); }
    // The first entry, the address of instances(), is for the caller to fill in.
    [[nodiscard]] std::span<std::uint64_t> instance_lists() noexcept { return instance_lists_; }
    [[nodiscard]] std::span<const SkinJob> skin_jobs() const noexcept { return skin_jobs_; }
    [[nodiscard]] std::span<const GpuJoint> joints() const noexcept { return joints_; }
    [[nodiscard]] std::uint32_t skinned_vertex_count() const noexcept { return skinned_vertex_count_; }

private:
    void add_objects(std::span<const Object> objects, const AssetStore::Reader& assets, std::vector<Problem>& problems,
                     const ParallelFor& parallel_for);
    void add_skinned_objects(const Frame& frame, std::span<const CullVolume> volumes, const AssetStore::Reader& assets,
                             std::vector<Problem>& problems);
    // Notes what must be skinned, and where its vertices will be.
    [[nodiscard]] MeshGeometry add_skin_job(const Mesh& mesh, std::span<const math::Mat4> joints,
                                            const GeometryStore& store);
    [[nodiscard]] std::size_t find_near_regions(const Frame& frame, std::span<const CullVolume> volumes,
                                                const AssetStore::Reader& assets, std::vector<Problem>& problems);
    void add_near_regions(std::size_t item_count, const AssetStore::Reader& assets, std::vector<Problem>& problems,
                          const ParallelFor& parallel_for);
    void make_draw_lists(const Frame& frame, const Volumes& volumes, const AssetStore::Reader& assets,
                         const ParallelFor& parallel_for);
};

} // namespace bytee::render::detail
