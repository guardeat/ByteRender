#pragma once

// Draws frames into images. Any warning of the validation layer fails the test (ByteGPU's DeviceFixture).

#include "support/error_text.hpp"
#include "support/gpu_fixture.hpp"
#include "support/image.hpp"

#include <bytee/gpu/graph/render_graph.hpp>
#include <bytee/render/renderer.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <span>
#include <vector>

namespace bytee::render::tests {

using bytee::tests::error_text;
using bytee::tests::Rgba8;
using bytee::tests::Rgba8Image;

// Declared in the order they need each other: the device outlives the renderer, that the graph.
struct RenderFixture : bytee::tests::DeviceFixture {
    static constexpr gpu::Format k_format = gpu::Format::RGBA8Srgb;
    static constexpr std::uint32_t k_size = 64;

    Renderer renderer;
    Assets& assets;
    Frame frame;
    gpu::Format target_format = k_format; // what draw() draws into: that of the renderer
    ParallelFor parallel_for;             // what draw() uses
    std::span<const Effect> view_effects; // of the first view draw() draws

    RenderFixture()
        : renderer(make_renderer(device))
        , assets(renderer.assets()) {}

    // The unwrapped value; a failure ends the test.
    template <class Value_>
    [[nodiscard]] static Value_ must(core::Result<Value_> result) {
        REQUIRE_MESSAGE(result.has_value(), error_text(result));
        return std::move(*result);
    }

    // An empty frame: black, so that only what is in it gives light.
    void clear_frame() {
        frame.clear();
        frame.background = {};
    }

    [[nodiscard]] Rgba8Image draw(const Camera& camera) { return std::move(draw({&camera, 1}).front()); }

    // One image per camera, all of one draw().
    [[nodiscard]] std::vector<Rgba8Image> draw(std::span<const Camera> cameras) {
        gpu::graph::RenderGraph graph{device};
        std::vector<gpu::Texture> targets;
        std::vector<View> views;
        for (const Camera& camera : cameras) {
            targets.push_back(
                must(device.create_texture({.extent = {.width = k_size, .height = k_size},
                                            .format = target_format,
                                            .usage = gpu::TextureUsage::ColorAttachment | gpu::TextureUsage::CopySrc,
                                            .debug_name = "target"})));
            views.push_back({.camera = camera,
                             .target = graph.import_texture(
                                 "target", targets.back(),
                                 {.before = gpu::ResourceState::Undefined, .after = gpu::ResourceState::CopySrc}),
                             .effects = views.empty() ? view_effects : std::span<const Effect>{}});
        }
        const core::Result<void> drawn = renderer.draw(graph, frame, views, parallel_for);
        REQUIRE_MESSAGE(drawn.has_value(), error_text(drawn));
        const auto executed = graph.execute();
        REQUIRE_MESSAGE(executed.has_value(), error_text(executed));

        std::vector<Rgba8Image> images;
        for (const gpu::Texture& target : targets) {
            Rgba8Image& image = images.emplace_back(Rgba8Image{.width = k_size, .height = k_size, .pixels = {}});
            image.pixels.resize(std::size_t{k_size} * k_size);
            const auto downloaded = device.download(target, std::as_writable_bytes(std::span{image.pixels}), {});
            REQUIRE_MESSAGE(downloaded.has_value(), error_text(downloaded));
        }
        return images;
    }

    [[nodiscard]] static Renderer make_renderer(gpu::Device& device, std::uint32_t sample_count = 4,
                                                std::span<const Surface> surfaces = {}, gpu::Format format = k_format) {
        return must(
            create_renderer(device, {.target_format = format, .sample_count = sample_count, .surfaces = surfaces}));
    }
};

// Colors that went through half floats and the tone mapping.
[[nodiscard]] inline bool is_near(Rgba8 a, Rgba8 b, int tolerance = 2) {
    return std::abs(a.r - b.r) <= tolerance && std::abs(a.g - b.g) <= tolerance && std::abs(a.b - b.b) <= tolerance;
}

[[nodiscard]] inline Rgba8 center(const Rgba8Image& image) {
    return image.at(image.width / 2, image.height / 2);
}

} // namespace bytee::render::tests
