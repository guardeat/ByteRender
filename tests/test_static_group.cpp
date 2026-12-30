#include "static_group.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <random>
#include <set>
#include <vector>

namespace math = bytee::math;
namespace render = bytee::render;
namespace detail = bytee::render::detail;

namespace {

render::Sphere bounds_of(const render::Object& object) {
    return {.center = object.transform.translation, .radius = object.transform.scale.x};
}

std::vector<render::Object> scattered_objects(std::uint32_t count) {
    std::mt19937 engine{5}; // NOLINT: the same numbers every time
    std::uniform_real_distribution<float> place{-100.0f, 100.0f};
    std::vector<render::Object> objects;
    for (std::uint32_t i = 0; i < count; ++i) {
        objects.push_back({.transform = {.translation = {place(engine), 0.1f * place(engine), place(engine)},
                                         .scale = {0.5f, 0.5f, 0.5f}},
                           .tag = i});
    }
    return objects;
}

} // namespace

TEST_CASE("Regions hold every object once and enclose it") {
    std::vector<render::Object> objects = scattered_objects(5000);
    const std::vector<detail::StaticRegion> regions = detail::divide_into_regions(objects, bounds_of);
    std::set<std::uint64_t> seen;
    for (const detail::StaticRegion& region : regions) {
        CHECK(region.items.count <= detail::k_max_region_objects);
        CHECK(region.items.count >= detail::k_max_region_objects / 2);
        for (std::uint32_t i = region.items.first; i < region.items.first + region.items.count; ++i) {
            const render::Sphere inner = bounds_of(objects[i]);
            CHECK(math::distance(inner.center, region.bounds.center) + inner.radius <= region.bounds.radius + 1e-3f);
            seen.insert(objects[i].tag);
        }
        CHECK(region.bounds.radius < 40.0f); // of a field 200 wide: neighbors are together
    }
    CHECK(seen.size() == objects.size());
}

TEST_CASE("Regions of few objects, of none, and of many at one place") {
    std::vector<render::Object> one = scattered_objects(1);
    CHECK(detail::divide_into_regions(one, bounds_of).size() == 1);
    std::vector<render::Object> none;
    CHECK(detail::divide_into_regions(none, bounds_of).empty());
    std::vector<render::Object> stacked(1000);
    CHECK(detail::divide_into_regions(stacked, bounds_of).size() == 8);
}
