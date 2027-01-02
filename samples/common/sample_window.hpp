#pragma once

#include <bytee/core/result.hpp>
#include <bytee/core/types.hpp>
#include <bytee/gpu/device.hpp>
#include <bytee/platform/platform.hpp>
#include <bytee/platform/window.hpp>

#include <cstdint>
#include <string_view>

namespace bytee::samples {

// The members are destroyed in reverse order: each needs the one before.
struct SampleWindow {
    platform::Platform system;
    platform::Window window;
    gpu::Swapchain swapchain;

    [[nodiscard]] core::Extent2D extent() const noexcept; // in pixels
};

[[nodiscard]] core::Result<SampleWindow> create_sample_window(gpu::Device& device, std::string_view title,
                                                              std::uint32_t frames_in_flight);

} // namespace bytee::samples
