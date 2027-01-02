#pragma once

#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>
#include <bytee/render/renderer.hpp>

#include <span>
#include <string>

namespace bytee::samples {

inline constexpr gpu::Format k_screenshot_format = gpu::Format::RGBA8Srgb;

// Draws `frame` into a 1280 x 720 image and writes it to `path` (binary PPM). The renderer's target format is
// k_screenshot_format.
[[nodiscard]] core::Result<void> write_screenshot(gpu::Device& device, render::Renderer& renderer,
                                                  const render::Frame& frame, const render::Camera& camera,
                                                  std::span<const render::Effect> effects, const std::string& path);

} // namespace bytee::samples
