#include "static_group.hpp"

#include <algorithm>

namespace bytee::render::detail {

namespace {

Box box_of_centers(std::span<const PlacedObject> objects) noexcept {
    Box box{.low = objects.front().bounds.center, .high = objects.front().bounds.center};
    for (const PlacedObject& placed : objects) {
        box = including(box, placed.bounds.center);
    }
    return box;
}

Sphere sphere_around(std::span<const PlacedObject> objects, math::Vec3 center) noexcept {
    Sphere sphere{.center = center};
    for (const PlacedObject& placed : objects) {
        sphere.radius = math::max(sphere.radius, math::distance(center, placed.bounds.center) + placed.bounds.radius);
    }
    return sphere;
}

float math::Vec3::* widest_axis(const Box& box) noexcept {
    const math::Vec3 size = box.high - box.low;
    if (size.x >= size.y && size.x >= size.z) {
        return &math::Vec3::x;
    }
    return size.y >= size.z ? &math::Vec3::y : &math::Vec3::z;
}

} // namespace

std::vector<StaticRegion> divide_into_regions(std::span<PlacedObject> objects) {
    std::vector<StaticRegion> regions;
    std::vector<Range> to_divide;
    if (!objects.empty()) {
        to_divide.push_back({.first = 0, .count = static_cast<std::uint32_t>(objects.size())});
    }
    while (!to_divide.empty()) {
        const Range range = to_divide.back();
        to_divide.pop_back();
        const std::span<PlacedObject> part = objects.subspan(range.first, range.count);
        const Box box = box_of_centers(part);
        if (range.count <= k_max_region_objects) {
            regions.push_back({.bounds = sphere_around(part, (box.low + box.high) * 0.5f), .items = range});
            continue;
        }
        const std::uint32_t half = range.count / 2;
        float math::Vec3::* const axis = widest_axis(box);
        std::ranges::nth_element(part, part.begin() + half, {},
                                 [axis](const PlacedObject& placed) { return placed.bounds.center.*axis; });
        to_divide.push_back({.first = range.first + half, .count = range.count - half});
        to_divide.push_back({.first = range.first, .count = half});
    }
    return regions;
}

StaticGroup make_static_group(std::vector<PlacedObject> objects) {
    StaticGroup group{.regions = divide_into_regions(objects)};
    group.items.reserve(objects.size());
    group.objects.reserve(objects.size());
    for (const PlacedObject& placed : objects) {
        group.items.push_back(
            {.bounds = placed.bounds, .mesh = placed.object.mesh, .mirrored = is_mirrored(placed.object.transform)});
        group.objects.push_back(placed.object);
    }
    return group;
}

} // namespace bytee::render::detail
