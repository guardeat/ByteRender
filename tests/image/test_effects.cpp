// The caller's own passes between the scene and tone mapping.

#include "filter_effect.hpp"
#include "render_fixture.hpp"

#include <algorithm>
#include <array>

namespace core = bytee::core;
namespace gpu = bytee::gpu;
namespace math = bytee::math;
namespace render = bytee::render;
using bytee::render::tests::center;
using bytee::render::tests::FilterEffect;
using bytee::render::tests::is_near;
using bytee::render::tests::RenderFixture;
using bytee::render::tests::Rgba8;
using bytee::render::tests::Rgba8Image;

namespace {

struct EffectsFixture : RenderFixture {
    FilterEffect first{must(FilterEffect::create_pipeline(device))};
    FilterEffect second{must(FilterEffect::create_pipeline(device))};
    const render::Camera camera{.position = {0.0f, 0.0f, 4.0f}};

    void add_square(float glow) {
        frame.background = {};
        frame.add({.mesh = must(assets.add_mesh(render::make_box({1.0f, 1.0f, 0.5f}))),
                   .material = must(assets.add_material({.base_color = {}, .emissive = {glow, glow, glow}})),
                   .transform = {.rotation = math::from_axis_angle(math::axis::z, 0.2f)}});
    }
};

struct FailingEffect {
    static core::Result<gpu::graph::TextureRef> add_passes(gpu::graph::RenderGraph&, const render::SceneImage&) {
        return core::make_error(core::ErrorCode::OutOfMemory, "no room for the effect");
    }
};

} // namespace

TEST_CASE_FIXTURE(EffectsFixture, "An effect that changes nothing leaves the picture as it was") {
    add_square(0.5f);
    const Rgba8Image without = draw(camera);
    const std::array effects{render::Effect{first}};
    view_effects = effects;
    const Rgba8Image with = draw(camera);
    CHECK(std::ranges::equal(without.pixels, with.pixels, [](Rgba8 a, Rgba8 b) { return is_near(a, b, 2); }));
    CHECK(is_near(center(without), center(with), 1));
}

TEST_CASE_FIXTURE(EffectsFixture, "Effects follow each other in their order") {
    frame.background = {0.1f, 0.1f, 0.1f};
    first.factor = {3.0f, 3.0f, 3.0f};
    second.offset = {0.2f, 0.0f, 0.0f};
    const std::array effects{render::Effect{first}, render::Effect{second}};
    view_effects = effects;
    const Rgba8 changed = center(draw(camera));
    view_effects = {};
    frame.background = {0.5f, 0.3f, 0.3f};
    CHECK(is_near(changed, center(draw(camera)), 1));
}

TEST_CASE_FIXTURE(EffectsFixture, "Effects know how far everything is") {
    first.per_distance = 0.1f;
    const std::array effects{render::Effect{first}};
    for (const std::uint32_t sample_count : {1u, 4u}) {
        renderer = make_renderer(device, sample_count);
        frame.clear();
        add_square(0.0f);
        view_effects = effects;
        const Rgba8Image image = draw(camera);
        view_effects = {};
        frame.clear();
        frame.background = {0.35f, 0.35f, 0.35f}; // the front of the box is 3.5 away
        CHECK(is_near(center(image), center(draw(camera)), 1));
        CHECK(image.at(1, 1).g > 250); // nothing there: far away
    }
}

TEST_CASE_FIXTURE(EffectsFixture, "Edges of very bright things stay smooth with effects") {
    add_square(100.0f);
    const std::array effects{render::Effect{first}};
    view_effects = effects;
    CHECK(std::ranges::count_if(draw(camera).pixels, [](Rgba8 pixel) { return pixel.g > 60 && pixel.g < 240; }) > 40);
}

TEST_CASE_FIXTURE(EffectsFixture, "Effects belong to one view") {
    frame.background = {0.3f, 0.3f, 0.3f};
    first.factor = {};
    const std::array effects{render::Effect{first}};
    view_effects = effects; // of the first
    const auto images = draw(std::array{camera, camera});
    CHECK(center(images[0]).g == 0);
    CHECK(center(images[1]).g > 100);
}

TEST_CASE_FIXTURE(EffectsFixture, "What is wrong with an effect is said") {
    const auto code_of = [&](const render::Effect& effect) {
        gpu::graph::RenderGraph graph{device};
        const gpu::Texture target = must(device.create_texture(
            {.extent = {.width = 64, .height = 64}, .format = k_format, .usage = gpu::TextureUsage::ColorAttachment}));
        const auto target_ref = graph.import_texture(
            "target", target, {.before = gpu::ResourceState::Undefined, .after = gpu::ResourceState::ColorAttachment});
        const auto drawn =
            renderer.draw(graph, frame, {.camera = camera, .target = target_ref, .effects = std::span{&effect, 1}});
        REQUIRE_FALSE(drawn.has_value());
        return drawn.error().code();
    };
    first.shrink = 2;
    CHECK(code_of(first) == core::ErrorCode::InvalidArgument);
    FailingEffect failing;
    CHECK(code_of(failing) == core::ErrorCode::OutOfMemory);
    CHECK(renderer.report().views.empty()); // not those of an earlier draw
    frame.background = {0.3f, 0.3f, 0.3f};
    CHECK(center(draw(camera)).g > 100); // and the next draw is as good as any
}
