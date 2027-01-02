#pragma once

#include "mesh_draw.hpp"
#include "range_allocator.hpp"

#include <bytee/gpu/handles.hpp>
#include <bytee/render/bounds.hpp>
#include <bytee/render/frame.hpp>

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace bytee::render::detail {

// What a frame needs of an object that never moves.
struct StaticItem {
    Sphere bounds; // in the world
    MeshId mesh;
    std::uint32_t material_slot = 0;
    bool mirrored = false;
};

// Objects close to each other: out of view or not, all at once.
struct StaticRegion {
    Sphere bounds;
    Range items;
};

struct StaticGroup {
    gpu::Buffer instances; // on the GPU, in the order of `items`
    std::uint64_t instances_address = 0;
    std::vector<StaticRegion> regions;
    std::vector<StaticItem> items;
    std::vector<std::uint32_t> material_slots; // of all items, each once
    std::vector<Object> objects;               // the same objects as they were given: not read while drawing
};

inline constexpr std::uint32_t k_max_region_objects = 128;

// Halves the objects along their widest extent until few enough are left. Reorders `objects`; every region is a range
// of it.
[[nodiscard]] std::vector<StaticRegion> divide_into_regions(std::span<Object> objects,
                                                            const std::function<Sphere(const Object&)>& bounds_of);

} // namespace bytee::render::detail
