// The chain every picture depends on: our shaders, ByteGPU's device and graph, and colors that survive the way to an
// sRGB image.

#include "fullscreen.vert.hpp"
#include "solid.frag.hpp"
#include "support/error_text.hpp"
#include "support/gpu_fixture.hpp"
#include "support/image.hpp"

#include <bytee/gpu/graph/render_graph.hpp>
#include <bytee/render/color.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace gpu = bytee::gpu;
namespace math = bytee::math;
namespace render = bytee::render;
using bytee::tests::DeviceFixture;
using bytee::tests::error_text;
using bytee::tests::Rgba8;

namespace {

constexpr std::uint32_t k_size = 8;
constexpr gpu::Format k_format = gpu::Format::RGBA8Srgb;

// Fills its target with one color.
class SolidPass {
private:
    gpu::GraphicsPipeline pipeline_;
    gpu::graph::TextureRef target_;
    math::Vec3 color_;

public:
    SolidPass(gpu::GraphicsPipeline pipeline, gpu::graph::TextureRef target, math::Vec3 color) noexcept
        : pipeline_(std::move(pipeline))
        , target_(target)
        , color_(color) {}

    void setup(gpu::graph::PassBuilder& builder) { builder.color_attachment({.texture = target_}); }
    void execute(gpu::graph::PassContext& context) {
        context.commands().bind_pipeline(pipeline_);
        context.commands().push_constants(color_);
        context.commands().draw(3);
    }
};

} // namespace

TEST_CASE_FIXTURE(DeviceFixture, "A color written as sRGB comes out of the GPU unchanged") {
    static constexpr std::array k_formats{k_format};
    auto pipeline = device.create_graphics_pipeline({.vertex = {.spirv = render::tests::shaders::fullscreen_vert},
                                                     .fragment = {.spirv = render::tests::shaders::solid_frag},
                                                     .color_formats = k_formats,
                                                     .debug_name = "solid"});
    REQUIRE_MESSAGE(pipeline.has_value(), error_text(pipeline));
    auto target = device.create_texture({.extent = {.width = k_size, .height = k_size},
                                         .format = k_format,
                                         .usage = gpu::TextureUsage::ColorAttachment | gpu::TextureUsage::CopySrc,
                                         .debug_name = "target"});
    REQUIRE_MESSAGE(target.has_value(), error_text(target));

    gpu::graph::RenderGraph graph{device};
    const gpu::graph::TextureRef target_ref = graph.import_texture(
        "target", *target, {.before = gpu::ResourceState::Undefined, .after = gpu::ResourceState::CopySrc});
    SolidPass pass{std::move(*pipeline), target_ref, render::srgb(0xFFC457)};
    graph.add_pass("solid", pass);
    const auto executed = graph.execute();
    REQUIRE_MESSAGE(executed.has_value(), error_text(executed));

    std::vector<Rgba8> pixels(k_size * k_size);
    const auto downloaded = device.download(*target, std::as_writable_bytes(std::span{pixels}), {});
    REQUIRE_MESSAGE(downloaded.has_value(), error_text(downloaded));
    for (const Rgba8& pixel : pixels) {
        CHECK(pixel == Rgba8{0xFF, 0xC4, 0x57, 0xFF});
    }
}
