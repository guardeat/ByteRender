// Several threads: drawing with the caller's, and loading while another one draws. Run under TSan, too.

#include "render_fixture.hpp"
#include "threads/thread_pool.hpp"

#include <bytee/math/scalar.hpp>
#include <bytee/render/explain.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <random>
#include <span>
#include <thread>
#include <vector>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;
using bytee::render::tests::center;
using bytee::render::tests::RenderFixture;
using bytee::render::tests::Rgba8;
using bytee::render::tests::ThreadPool;
using bytee::tests::Rgba8Image;

namespace {

struct ThreadsFixture : RenderFixture {
    ThreadPool threads{3};

    // As draw(), with the threads.
    Rgba8Image draw_parallel(const render::Camera& camera) {
        parallel_for = threads;
        Rgba8Image image = draw(camera);
        parallel_for = {};
        return image;
    }
    // Thousands of objects: moving, static, transparent, broken.
    void fill_frame() {
        const std::array meshes{must(assets.add_mesh(render::make_box({0.4f, 0.4f, 0.4f}))),
                                must(assets.add_mesh(render::make_sphere(0.5f, 8, 12)))};
        const std::array materials{
            must(assets.add_material({.base_color = {0.9f, 0.3f, 0.2f}})),
            must(assets.add_material(
                {.base_color = {0.2f, 0.4f, 0.9f}, .alpha_mode = render::AlphaMode::Transparent, .opacity = 0.5f}))};
        std::mt19937 random{5}; // NOLINT: the same numbers every time
        std::uniform_real_distribution<float> place{-30.0f, 30.0f};
        const auto make_object = [&](std::uint64_t tag) {
            return render::Object{.mesh = meshes[random() % 2],
                                  .material = materials[random() % 8 == 0 ? 1 : 0],
                                  .transform = {.translation = {place(random), place(random), place(random)}},
                                  .tag = tag};
        };
        std::vector<render::Object> still;
        for (std::uint64_t i = 0; i < 6000; ++i) {
            still.push_back(make_object(i));
            render::Object moving = make_object(10000 + i);
            if (i % 1000 == 700) {
                moving.mesh = {};
            }
            frame.add(moving);
        }
        frame.add(must(assets.add_static_group(still)));
        frame.sun = render::Sun{};
    }
};

} // namespace

TEST_CASE("Loops cover everything once, with and without threads") {
    ThreadPool threads{3};
    for (const render::ParallelFor& parallel_for : {render::ParallelFor{}, render::ParallelFor{threads}}) {
        for (const std::size_t count : {0u, 1u, 7u, 64u, 1000u}) {
            std::vector<std::atomic<int>> visits(count);
            parallel_for(count, 7, [&](std::size_t begin, std::size_t end) {
                for (std::size_t i = begin; i < end; ++i) {
                    ++visits[i];
                }
            });
            CHECK(std::ranges::all_of(visits, [](const std::atomic<int>& visit) { return visit == 1; }));
        }
    }
}

TEST_CASE_FIXTURE(ThreadsFixture, "A picture does not depend on the number of threads") {
    fill_frame();
    const render::Camera camera{.position = {0.0f, 0.0f, 20.0f}};
    const Rgba8Image alone = draw(camera);
    const render::Report report = renderer.report();
    const Rgba8Image together = draw_parallel(camera);
    CHECK(std::ranges::equal(alone.pixels, together.pixels));
    CHECK(renderer.report().views[0].objects == report.views[0].objects);
    CHECK(renderer.report().views[0].draw_calls == report.views[0].draw_calls);
    REQUIRE(renderer.report().problems.size() == 1);
    CHECK(renderer.report().problems[0].count == 6);
    CHECK(renderer.report().problems[0].first_tag == 10700);
}

TEST_CASE_FIXTURE(ThreadsFixture, "Reserved assets appear once they are filled") {
    const render::MeshId mesh = must(assets.reserve_mesh());
    const render::TextureId texture = must(assets.reserve_texture());
    const render::MaterialId material =
        must(assets.add_material({.base_color = {}, .emissive = {0.5f, 0.5f, 0.5f}, .emissive_texture = texture}));
    frame.background = {};
    frame.add({.mesh = mesh, .material = material, .tag = 1});
    const render::Camera camera{.position = {0.0f, 0.0f, 3.0f}};

    CHECK(center(draw(camera)).r == 0);
    CHECK(renderer.report().problems.empty());
    CHECK(render::explain(assets, frame, camera, {64, 64}, 1) == render::Visibility::LoadingMesh);
    CHECK_FALSE(assets.bounds(mesh).has_value());
    CHECK_FALSE(assets.add_static_group(frame.objects()).has_value());

    const render::MeshData box = render::make_box({1.0f, 1.0f, 1.0f});
    std::thread{[&] { CHECK(assets.fill(mesh, box).has_value()); }}.join();
    CHECK(center(draw(camera)).b > 150); // white until the texture is there

    const std::array red{Rgba8{.r = 255, .g = 0, .b = 0, .a = 255}};
    const render::TextureDesc pixel{.width = 1, .height = 1, .pixels = std::as_bytes(std::span{red})};
    CHECK(assets.fill(texture, pixel).has_value());
    CHECK(center(draw(camera)).b == 0);
    CHECK(center(draw(camera)).r > 150);

    CHECK(assets.fill(mesh, box).error().code() == core::ErrorCode::InvalidArgument); // once only
    CHECK(assets.fill(texture, pixel).error().code() == core::ErrorCode::InvalidArgument);
}

TEST_CASE_FIXTURE(ThreadsFixture, "What is removed while it is loaded stays removed") {
    const render::MeshId mesh = must(assets.reserve_mesh());
    const render::TextureId texture = must(assets.reserve_texture());
    assets.remove(mesh);
    assets.remove(texture);
    CHECK(assets.fill(mesh, render::make_box({1.0f, 1.0f, 1.0f})).has_value());
    const std::array red{Rgba8{.r = 255, .g = 0, .b = 0, .a = 255}};
    CHECK(assets.fill(texture, {.width = 1, .height = 1, .pixels = std::as_bytes(std::span{red})}).has_value());
    CHECK_FALSE(assets.bounds(mesh).has_value());
}

TEST_CASE_FIXTURE(ThreadsFixture, "Loading, changing and removing on other threads while one draws") {
    fill_frame();
    std::array<render::MeshId, 32> meshes;
    for (render::MeshId& mesh : meshes) {
        mesh = must(assets.reserve_mesh());
        frame.add({.mesh = mesh});
    }
    std::atomic<int> failures = 0;
    const auto load = [&](std::size_t first) {
        const std::array<Rgba8, 4> pixels{};
        for (std::size_t i = first; i < meshes.size(); i += 2) {
            failures += assets.fill(meshes[i], render::make_sphere(0.3f)).has_value() ? 0 : 1;
            const auto texture =
                assets.add_texture({.width = 2, .height = 2, .pixels = std::as_bytes(std::span{pixels})});
            const auto material = assets.add_material({.base_color_texture = texture.value_or(render::TextureId{})});
            const std::array objects{
                render::Object{.mesh = meshes[i], .material = material.value_or(render::MaterialId{})}};
            const auto group = assets.add_static_group(objects);
            failures += texture && material && group && assets.set_material(*material, {}) ? 0 : 1;
            assets.remove(group.value_or(render::StaticGroupId{}));
            assets.remove(texture.value_or(render::TextureId{}));
            assets.remove(material.value_or(render::MaterialId{}));
            if (i % 4 == 0) {
                assets.remove(meshes[i]);
            }
        }
    };
    std::array loaders{std::thread{load, std::size_t{0}}, std::thread{load, std::size_t{1}}};
    for (int i = 0; i < 20; ++i) {
        static_cast<void>(draw_parallel({.position = {0.0f, 0.0f, 20.0f}}));
    }
    for (std::thread& loader : loaders) {
        loader.join();
    }
    CHECK(failures == 0);
    static_cast<void>(draw_parallel({.position = {0.0f, 0.0f, 20.0f}}));
    const std::vector<render::Problem>& problems = renderer.report().problems;
    const auto unknown = std::ranges::find(problems, render::ProblemKind::UnknownMesh, &render::Problem::kind);
    REQUIRE(unknown != problems.end());
    CHECK(unknown->count == 6 + 8);
}
