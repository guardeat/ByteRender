#include "screenshot.hpp"

#include <bytee/gpu/graph/render_graph.hpp>

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <span>
#include <utility>
#include <vector>

namespace bytee::samples {

namespace {

constexpr core::Extent3D k_extent{.width = 1280, .height = 720};

core::Result<void> write_ppm(const std::string& path, std::span<const std::byte> rgba) {
    std::ofstream file{path, std::ios::binary};
    file << "P6\n" << k_extent.width << ' ' << k_extent.height << "\n255\n";
    for (std::size_t i = 0; i < rgba.size(); i += 4) {
        for (const std::byte channel : rgba.subspan(i, 3)) {
            file.put(static_cast<char>(channel));
        }
    }
    if (!file) {
        return core::make_error(core::ErrorCode::Unknown, "cannot write '{}'", path);
    }
    return {};
}

} // namespace

core::Result<void> write_screenshot(gpu::Device& device, render::Renderer& renderer, const render::Frame& frame,
                                    const render::Camera& camera, std::span<const render::Effect> effects,
                                    const std::string& path) {
    core::Result<gpu::Texture> target =
        device.create_texture({.extent = k_extent,
                               .format = k_screenshot_format,
                               .usage = gpu::TextureUsage::ColorAttachment | gpu::TextureUsage::CopySrc,
                               .debug_name = "screenshot"});
    if (!target) {
        return std::move(target).error();
    }
    gpu::graph::RenderGraph graph{device};
    const gpu::graph::TextureRef target_ref = graph.import_texture(
        "screenshot", *target, {.before = gpu::ResourceState::Undefined, .after = gpu::ResourceState::CopySrc});
    BYTEE_TRY(renderer.draw(graph, frame, {.camera = camera, .target = target_ref, .effects = effects}));
    BYTEE_TRY(graph.execute());
    std::vector<std::byte> pixels(std::size_t{k_extent.width} * k_extent.height * 4);
    BYTEE_TRY(device.download(*target, pixels, {}));
    return write_ppm(path, pixels);
}

} // namespace bytee::samples
