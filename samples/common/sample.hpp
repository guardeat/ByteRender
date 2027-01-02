#pragma once

// The part every sample shares: a window, a device, a renderer and the loop.
//
//   <sample> [--frames N] [--screenshot file.ppm [--time seconds]]
//
// --frames: end after N pictures, for automated runs. --screenshot: draw one picture without a window, as the scene is
// after that time.

#include <bytee/core/result.hpp>
#include <bytee/gpu/device.hpp>
#include <bytee/platform/input.hpp>
#include <bytee/render/renderer.hpp>

#include <span>
#include <string_view>

namespace bytee::samples {

class Scene {
public:
    Scene() = default;
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;
    virtual ~Scene() = default;

    // For the renderer, which is created first.
    [[nodiscard]] virtual std::span<const render::Surface> surfaces() const { return {}; }
    // Makes what the scene needs of the GPU besides meshes and the like, before load(). Most need nothing.
    [[nodiscard]] virtual core::Result<void> create(gpu::Device& /*device*/) { return {}; }
    // Gives back what create() made, before the device goes.
    virtual void release() noexcept {}
    // The mouse looks around: it is not seen and does not leave the window.
    [[nodiscard]] virtual bool captures_mouse() const { return false; }
    // Loads what the scene needs, once. `assets` stays where it is until the last update().
    [[nodiscard]] virtual core::Result<void> load(render::Assets& assets) = 0;
    // Moves on by `seconds` and describes what is seen now. `frame` is empty.
    [[nodiscard]] virtual render::Camera update(float seconds, const platform::Input& input, render::Frame& frame) = 0;
    // Between the scene and tone mapping.
    [[nodiscard]] virtual std::span<const render::Effect> effects() const { return {}; }
};

// The body of main(): its exit code.
[[nodiscard]] int run_sample(std::string_view title, Scene& scene, int argc, char** argv);

} // namespace bytee::samples
