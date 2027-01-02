#include "draw_list.hpp"
#include "scene_items.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <map>
#include <random>
#include <vector>

namespace math = bytee::math;
namespace render = bytee::render;
namespace detail = bytee::render::detail;
using detail::MeshVariant;

namespace {

constexpr MeshVariant k_mirrored{.sides = detail::DrawnSides::Back};

constexpr detail::CullVolume k_everything{
    .forward = {0.0f, 0.0f, 1.0f}, .sides = {.offset = 1e9f}, .top_and_bottom = {.offset = 1e9f}, .near_depth = -1e9f};
// Sees what has a positive X only.
constexpr detail::CullVolume k_right_half{
    .forward = {1.0f, 0.0f, 0.0f}, .sides = {.offset = 1e9f}, .top_and_bottom = {.offset = 1e9f}, .near_depth = 0.0f};

struct TestObject {
    float x = 0.0f;
    std::uint32_t mesh = 0;
    MeshVariant variant;
};

// A mesh is known by its first index here.
detail::MeshGeometry geometry_of(std::uint32_t mesh) {
    return {.page = mesh % 3, .vertices = detail::VertexSource{}, .first_index = mesh, .index_count = 3};
}

detail::SceneItems make_scene(const std::vector<TestObject>& objects) {
    detail::SceneItems scene;
    scene.begin_frame();
    const std::span<detail::SceneItem> items = scene.add(objects.size());
    for (std::uint32_t i = 0; i < objects.size(); ++i) {
        items[i] = {.bounds = {.center = {objects[i].x, 0.0f, 0.0f}, .radius = 0.1f},
                    .batch = detail::batch_key(objects[i].mesh, objects[i].variant),
                    .object = i,
                    .is_drawn = true};
    }
    scene.find_batches(items, [&](const detail::SceneItem& item) { return geometry_of(objects[item.object].mesh); });
    scene.finish();
    return scene;
}

detail::GpuInstance instance_of(std::uint32_t object) {
    return {.transform = {}, .material = object}; // so that the test can tell them apart
}

void build(detail::DrawList& list, detail::SceneItems& scene, detail::InstanceList& instances) {
    list.place(scene, instances);
    instances.make({}, instance_of);
    list.build(scene);
}

// How often each object is drawn, checking that every draw only has objects of its mesh.
std::map<std::uint32_t, int> objects_drawn(const detail::DrawList& list, const detail::InstanceList& instances,
                                           const std::vector<TestObject>& objects) {
    std::map<std::uint32_t, int> drawn;
    for (const detail::MeshDraw& draw : list.draws()) {
        for (const std::uint32_t instance :
             list.visible_instances().subspan(draw.first_instance, draw.instance_count)) {
            const std::uint32_t object = instances.instances()[instance].material;
            CHECK(objects[object].mesh == draw.geometry.first_index);
            CHECK(objects[object].variant == draw.variant);
            ++drawn[object];
        }
    }
    return drawn;
}

} // namespace

TEST_CASE("One draw per distinct mesh and variant, however many objects") {
    std::vector<TestObject> objects;
    for (std::uint32_t i = 0; i < 1000; ++i) {
        objects.push_back({.x = 1.0f, .mesh = i % 5});
    }
    objects.push_back({.x = 1.0f, .mesh = 2, .variant = k_mirrored});
    detail::SceneItems scene = make_scene(objects);
    detail::InstanceList instances;
    detail::DrawList list;
    list.cull(scene.items(), k_everything);
    build(list, scene, instances);
    CHECK(list.draws().size() == 6);
    CHECK(objects_drawn(list, instances, objects).size() == objects.size());
    CHECK(list.draws().back().variant == k_mirrored);
}

TEST_CASE("Random scenes: every visible object is drawn once, by few changes of buffers") {
    std::mt19937 random{3}; // NOLINT: the same numbers every time
    const auto pick = [&random](std::uint32_t count) { return static_cast<std::uint32_t>(random() % count); };
    detail::InstanceList instances;
    detail::DrawList all;
    detail::DrawList right;
    for (int round = 0; round < 50; ++round) { // the lists are reused, as from frame to frame
        std::vector<TestObject> objects;
        for (std::uint32_t i = pick(300); i > 0; --i) {
            objects.push_back({.x = pick(2) == 0 ? 1.0f : -1.0f,
                               .mesh = pick(20),
                               .variant = pick(4) == 0 ? k_mirrored : MeshVariant{}});
        }
        detail::SceneItems scene = make_scene(objects);
        instances.clear();
        right.cull(scene.items(), k_right_half);
        build(right, scene, instances);
        CHECK(instances.instances().size() == right.visible_instances().size()); // nothing else is sent to the GPU
        all.cull(scene.items(), k_everything);
        build(all, scene, instances);
        CHECK(instances.instances().size() == objects.size()); // each once, though two views show some

        const auto drawn_right = objects_drawn(right, instances, objects);
        CHECK(drawn_right.size() == static_cast<std::size_t>(std::ranges::count(objects, 1.0f, &TestObject::x)));
        for (const auto& [object, count] : drawn_right) {
            CHECK(count == 1);
            CHECK(objects[object].x > 0.0f);
        }
        CHECK(objects_drawn(all, instances, objects).size() == objects.size());
        CHECK(std::ranges::is_sorted(all.draws(), {}, [](const detail::MeshDraw& draw) {
            return std::pair{draw.variant.index(), draw.geometry.page};
        }));
    }
}

TEST_CASE("A scene without objects draws nothing") {
    detail::SceneItems scene = make_scene({});
    detail::InstanceList instances;
    detail::DrawList list;
    list.cull(scene.items(), k_everything);
    build(list, scene, instances);
    CHECK(list.draws().empty());
    CHECK(list.visible_instances().empty());
}

TEST_CASE("Transparent objects come after all others, from the farthest to the nearest") {
    constexpr MeshVariant k_glass{.alpha = render::AlphaMode::Transparent};
    const std::vector<TestObject> objects{
        {.x = 1.0f, .mesh = 0, .variant = k_glass}, {.x = 5.0f, .mesh = 1},
        {.x = 4.0f, .mesh = 0, .variant = k_glass}, {.x = 3.0f, .mesh = 0, .variant = k_glass},
        {.x = 2.0f, .mesh = 2, .variant = k_glass}, {.x = 6.0f, .mesh = 0}};
    detail::SceneItems scene = make_scene(objects);
    detail::InstanceList instances;
    detail::DrawList list;
    list.cull(scene.items(), k_right_half);
    build(list, scene, instances);
    CHECK(list.solid_draws().size() == 2);
    REQUIRE(list.transparent_draws().size() == 3); // 4 and 3 are neighbors of the same mesh: one draw
    std::vector<float> places;
    for (const detail::MeshDraw& draw : list.transparent_draws()) {
        for (const std::uint32_t instance :
             list.visible_instances().subspan(draw.first_instance, draw.instance_count)) {
            places.push_back(objects[instances.instances()[instance].material].x);
        }
    }
    CHECK(places == std::vector{4.0f, 3.0f, 2.0f, 1.0f});
    CHECK(objects_drawn(list, instances, objects).size() == objects.size());

    detail::CullVolume sun = k_right_half; // light passes through
    sun.shows_transparent = false;
    scene = make_scene(objects); // the next frame
    instances.clear();
    list.cull(scene.items(), sun);
    build(list, scene, instances);
    CHECK(list.transparent_draws().empty());
    CHECK(list.report().objects == 2);
    CHECK(instances.instances().size() == 2);
}

TEST_CASE("What lies around a place is found once, for all who look from there") {
    std::vector<TestObject> objects;
    for (int i = -50; i <= 50; ++i) {
        objects.push_back({.x = 0.25f * static_cast<float>(i)});
    }
    detail::SceneItems scene = make_scene(objects);
    std::vector<std::uint32_t> nearby;
    detail::find_around(scene.items(), {.center = {1.0f, 0.0f, 0.0f}, .radius = 2.0f}, nearby);
    CHECK(nearby.size() == 17); // from -1 to 3
    CHECK(std::ranges::all_of(nearby, [&](std::uint32_t item) { return std::abs(objects[item].x - 1.0f) <= 2.0f; }));

    detail::InstanceList instances;
    detail::DrawList right;
    right.cull(scene.items(), nearby, k_right_half);
    build(right, scene, instances);
    CHECK(objects_drawn(right, instances, objects).size() == 13); // from 0 on
}
