// Filling a frame and drawing it allocate nothing once sizes have settled.

#include "allocation/allocation_counter.hpp"
#include "image/render_fixture.hpp"
#include "threads/thread_pool.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <new>

namespace gpu = bytee::gpu;
namespace render = bytee::render;
using bytee::render::tests::RenderFixture;
using bytee::tests::allocations_of;

namespace {

// Threads that count what the loops allocate on them: the counter only knows the thread it is asked on.
class CountingThreads {
private:
    render::tests::ThreadPool threads_{2};
    std::atomic<std::size_t> allocations_ = 0;

public:
    template <class Function_>
    void parallel_for(std::size_t count, std::size_t range_size, Function_ function) {
        threads_.parallel_for(count, range_size, [&](std::size_t begin, std::size_t end) {
            allocations_ += allocations_of([&] { function(begin, end); });
        });
    }
    // Since the last time.
    [[nodiscard]] std::size_t take_allocations() noexcept { return allocations_.exchange(0); }
};

} // namespace

TEST_CASE("The counter counts") {
    // Called by name: the compiler may leave out what a new expression allocates.
    CHECK(allocations_of([] { ::operator delete(::operator new(16)); }) == 1);
}

TEST_CASE_FIXTURE(RenderFixture, "Frames allocate nothing once sizes have settled") {
    const render::MeshId box = must(assets.add_mesh(render::make_box({0.5f, 0.5f, 0.5f})));
    const render::MeshId sphere = must(assets.add_mesh(render::make_sphere(0.5f)));
    const bytee::gpu::Texture target = must(device.create_texture({.extent = {.width = k_size, .height = k_size},
                                                                   .format = k_format,
                                                                   .usage = gpu::TextureUsage::ColorAttachment}));
    gpu::graph::RenderGraph graph{device};
    render::MeshData posable = render::make_box({0.5f, 0.5f, 0.5f});
    posable.skin.assign(posable.vertices.size(), {.weights = {1.0f, 0.0f, 0.0f, 0.0f}});
    const render::MeshId skinned = must(assets.add_mesh(posable));
    const render::StaticGroupId group = must(assets.add_static_group(std::array{render::Object{.mesh = box}}));
    const std::array<bytee::math::Mat4, 1> pose{};
    CountingThreads threads;
    std::size_t in_frame = 0;
    std::size_t in_draw = 0;
    std::size_t in_loops = 0;
    for (int round = 0; round < 8; ++round) {
        const bool settled = round >= 4;
        const std::size_t filling = allocations_of([&] {
            frame.clear();
            frame.sun = render::Sun{};
            frame.sky = render::Sky{};
            frame.add(group);
            frame.add({.mesh = skinned, .transform = {.translation = {0.0f, 0.0f, -5.0f}}}, pose);
            frame.add_light(render::PointLight{.position = {0.0f, 0.0f, -5.0f}, .casts_shadows = true});
            frame.add_line({}, {0.0f, 0.0f, -5.0f}, {1.0f, 1.0f, 1.0f, 1.0f});
            for (int i = 0; i < 5000; ++i) {
                const float x = static_cast<float>(i % 20) - 10.0f;
                const float y = static_cast<float>(i / 20 % 25) - 12.0f;
                frame.add({.mesh = i % 2 == 0 ? box : sphere, .transform = {.translation = {x, y, -20.0f}}});
            }
        });
        graph.reset();
        const gpu::graph::TextureRef target_ref = graph.import_texture(
            "target", target, {.before = gpu::ResourceState::Undefined, .after = gpu::ResourceState::ColorAttachment});
        const render::View view{.camera = {.bloom = 0.1f}, .target = target_ref};
        const std::size_t drawing =
            allocations_of([&] { REQUIRE(renderer.draw(graph, frame, view, threads).has_value()); });
        REQUIRE(graph.execute().has_value());
        in_frame += settled ? filling : 0;
        in_draw += settled ? drawing : 0;
        const std::size_t looping = threads.take_allocations();
        in_loops += settled ? looping : 0;
    }
    CHECK(in_frame == 0);
    CHECK(in_draw == 0);
    CHECK(in_loops == 0);
    REQUIRE(device.wait_idle().has_value());
}
