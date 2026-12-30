#include "static_group.hpp"

#include <algorithm>

namespace bytee::render::detail {

namespace {

struct Box {
    math::Vec3 low;
    math::Vec3 high;
};

Box box_of_centers(std::span<const Object> objects, const std::function<Sphere(const Object&)>& bounds_of) {
    Box box{.low = bounds_of(objects.front()).center, .high = bounds_of(objects.front()).center};
    for (const Object& object : objects) {
        const math::Vec3 center = bounds_of(object).center;
        box.low = math::min(box.low, center);
        box.high = math::max(box.high, center);
    }
    return box;
}

Sphere sphere_around(std::span<const Object> objects, const Box& box,
                     const std::function<Sphere(const Object&)>& bounds_of) {
    Sphere sphere{.center = (box.low + box.high) * 0.5f};
    for (const Object& object : objects) {
        const Sphere inner = bounds_of(object);
        sphere.radius = math::max(sphere.radius, math::distance(sphere.center, inner.center) + inner.radius);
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

std::vector<StaticRegion> divide_into_regions(std::span<Object> objects,
                                              const std::function<Sphere(const Object&)>& bounds_of) {
    std::vector<StaticRegion> regions;
    std::vector<Range> to_divide;
    if (!objects.empty()) {
        to_divide.push_back({.first = 0, .count = static_cast<std::uint32_t>(objects.size())});
    }
    while (!to_divide.empty()) {
        const Range range = to_divide.back();
        to_divide.pop_back();
        const std::span<Object> part = objects.subspan(range.first, range.count);
        const Box box = box_of_centers(part, bounds_of);
        if (range.count <= k_max_region_objects) {
            regions.push_back({.bounds = sphere_around(part, box, bounds_of), .items = range});
            continue;
        }
        const std::uint32_t half = range.count / 2;
        float math::Vec3::* const axis = widest_axis(box);
        std::ranges::nth_element(part, part.begin() + half, {},
                                 [&](const Object& object) { return bounds_of(object).center.*axis; });
        to_divide.push_back({.first = range.first + half, .count = range.count - half});
        to_divide.push_back({.first = range.first, .count = half});
    }
    return regions;
}

} // namespace bytee::render::detail
