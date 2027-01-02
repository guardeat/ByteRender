#include "sample_window.hpp"

#include "to_native_window.hpp"

#include <utility>

namespace bytee::samples {

namespace {

core::Extent2D extent_of(const platform::Window& window) noexcept {
    const platform::Size size = window.framebuffer_size();
    return {.width = size.width, .height = size.height};
}

core::Error to_core(const platform::Error& error) {
    return core::make_error(core::ErrorCode::Unknown, "{}", error.message);
}

} // namespace

core::Extent2D SampleWindow::extent() const noexcept {
    return extent_of(window);
}

core::Result<SampleWindow> create_sample_window(gpu::Device& device, std::string_view title,
                                                std::uint32_t frames_in_flight) {
    platform::Result<platform::Platform> system = platform::Platform::create();
    if (!system) {
        return to_core(system.error());
    }
    platform::Result<platform::Window> window = system->create_window({.title = title});
    if (!window) {
        return to_core(window.error());
    }
    core::Result<gpu::Swapchain> swapchain =
        device.create_swapchain({.window = to_native_window(window->native_handle()),
                                 .extent = extent_of(*window),
                                 .frames_in_flight = frames_in_flight});
    if (!swapchain) {
        return std::move(swapchain).error();
    }
    return SampleWindow{.system = std::move(*system), .window = std::move(*window), .swapchain = std::move(*swapchain)};
}

} // namespace bytee::samples
