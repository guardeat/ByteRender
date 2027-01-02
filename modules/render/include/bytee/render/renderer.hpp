#pragma once

#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>
#include <bytee/gpu/format.hpp>
#include <bytee/gpu/graph/render_graph.hpp>
#include <bytee/render/assets.hpp>
#include <bytee/render/camera.hpp>
#include <bytee/render/effect.hpp>
#include <bytee/render/frame.hpp>
#include <bytee/render/parallel_for.hpp>
#include <bytee/render/report.hpp>
#include <bytee/render/surface.hpp>

#include <cstdint>
#include <memory>
#include <span>

namespace bytee::render {

namespace detail {
class RendererState;
} // namespace detail

inline constexpr std::uint32_t k_max_views = 8;              // of one draw()
inline constexpr std::uint32_t k_max_light_shadow_maps = 64; // that RendererDesc::max_light_shadow_maps can ask for

struct RendererDesc {
    gpu::Format target_format = gpu::Format::BGRA8Srgb; // of every View::target
    // How many draws the GPU may be behind: the swapchain's number, or more.
    std::uint32_t frames_in_flight = 2;
    // Per pixel, for smooth edges: 1 (jagged), 2, 4 or 8. 4 works on every GPU; others may give NotSupported.
    std::uint32_t sample_count = 4;
    // Texels per side of each of the four shadow maps a view has where the sun shines: 64 to 8192. Twice as many make
    // shadows twice as sharp, for four times the memory (at 2048: 64 MB per view).
    std::uint32_t shadow_resolution = 2048;
    // For the shadows of point and spot lights (PointLight::casts_shadows): how many maps a frame can have, and the
    // texels per side of each, 64 to 8192. A spot light needs one map, a point light six. Lights beyond it shine
    // without shadows, the farthest from every camera first, and the report says so. Memory is used for as many maps as
    // there are at the time (at 1024: 4 MB each). 0: none, ever, which also makes create_renderer() faster.
    std::uint32_t max_light_shadow_maps = 24;
    std::uint32_t light_shadow_resolution = 1024;
    // The program's own ways for materials to look, for MaterialDesc::surface; at most k_max_surfaces. Read by
    // create_renderer() only. Each takes some milliseconds to compile.
    std::span<const Surface> surfaces;
    AssetLimits limits;
};

// One picture of the frame: a camera and the texture it is drawn into.
struct View {
    Camera camera;
    gpu::graph::TextureRef target;
    // What the caller does with the light before it is tone mapped: fog, color grading, ambient occlusion. One after
    // the other. The list is read during draw() only, but the effects must live until the graph has executed. Without
    // any, nothing is paid for them.
    std::span<const Effect> effects;
};

// Turns frames into passes of a render graph. Used by one thread at a time.
class Renderer {
private:
    Assets assets_;
    std::unique_ptr<detail::RendererState> state_;

public:
    ~Renderer();
    Renderer(Renderer&&) noexcept;
    Renderer& operator=(Renderer&&) noexcept;
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    [[nodiscard]] Assets& assets() noexcept { return assets_; }
    [[nodiscard]] const Assets& assets() const noexcept { return assets_; }

    // Adds the passes that draw `frame` to `graph`. Everything is read from `frame` before this returns. The passes
    // live in the renderer: execute the graph before the next draw(). Call it once per frame and pass all its views
    // together. `parallel_for`: the caller's threads, if it has some to spare; pass its job pool as it is. The picture
    // is the same with any number of them. Errors: InvalidArgument (no views, more than k_max_views, or more in
    // the frame than k_max_frame_objects and k_max_frame_static_groups; an effect returned a texture of another size,
    // or with several samples), OutOfMemory, DeviceLost, and those of the effects. After one, do not execute the graph:
    // reset it.
    [[nodiscard]] core::Result<void> draw(gpu::graph::RenderGraph& graph, const Frame& frame,
                                          std::span<const View> views, const ParallelFor& parallel_for = {});
    [[nodiscard]] core::Result<void> draw(gpu::graph::RenderGraph& graph, const Frame& frame, const View& view,
                                          const ParallelFor& parallel_for = {}) {
        return draw(graph, frame, std::span{&view, 1}, parallel_for);
    }

    // About the last draw(); changes with the next. What went wrong is here, not in a log.
    [[nodiscard]] const Report& report() const noexcept;

private:
    friend core::Result<Renderer> create_renderer(gpu::Device& device, const RendererDesc& desc);

    Renderer(Assets assets, std::unique_ptr<detail::RendererState> state) noexcept;
};

// Compiles every shader there will ever be: do it while loading. `device` must outlive the renderer and stay where it
// is. Fails with InvalidArgument (a number outside its range, two surfaces of one name), NotSupported (sample_count),
// OutOfMemory or DeviceLost.
[[nodiscard]] core::Result<Renderer> create_renderer(gpu::Device& device, const RendererDesc& desc);

} // namespace bytee::render
