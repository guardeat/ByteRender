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

std::vector<detail::PlacedObject> scattered_objects(std::uint32_t count) {
    std::mt19937 engine{5}; // NOLINT: the same numbers every time
    std::uniform_real_distribution<float> place{-100.0f, 100.0f};
    std::vector<detail::PlacedObject> objects;
    for (std::uint32_t i = 0; i < count; ++i) {
        const math::Vec3 center{place(engine), 0.1f * place(engine), place(engine)};
        objects.push_back({.object = {.tag = i}, .bounds = {.center = center, .radius = 0.5f}});
    }
    return objects;
}

} // namespace

TEST_CASE("Regions hold every object once and enclose it") {
    std::vector<detail::PlacedObject> objects = scattered_objects(5000);
    const std::vector<detail::StaticRegion> regions = detail::divide_into_regions(objects);
    std::set<std::uint64_t> seen;
    for (const detail::StaticRegion& region : regions) {
        CHECK(region.items.count <= detail::k_max_region_objects);
        CHECK(region.items.count >= detail::k_max_region_objects / 2);
        for (std::uint32_t i = region.items.first; i < region.items.first + region.items.count; ++i) {
            const render::Sphere inner = objects[i].bounds;
            CHECK(math::distance(inner.center, region.bounds.center) + inner.radius <= region.bounds.radius + 1e-3f);
            seen.insert(objects[i].object.tag);
        }
        CHECK(region.bounds.radius < 40.0f); // of a field 200 wide: neighbors are together
    }
    CHECK(seen.size() == objects.size());
}

TEST_CASE("Regions of few objects, of none, and of many at one place") {
    std::vector<detail::PlacedObject> one = scattered_objects(1);
    CHECK(detail::divide_into_regions(one).size() == 1);
    std::vector<detail::PlacedObject> none;
    CHECK(detail::divide_into_regions(none).empty());
    std::vector<detail::PlacedObject> stacked(1000);
    CHECK(detail::divide_into_regions(stacked).size() == 8);
}
