#pragma once

// The part every sample shares: a window, a device, a renderer and the loop.
//
//   <sample> [--frames N] [--screenshot file.ppm [--time seconds]]
//
// --frames: end after N pictures, for automated runs. --screenshot: draw one picture without a window, as the scene is
// after that time.

#include <bytee/core/result.hpp>
#include <bytee/platform/input.hpp>
#include <bytee/render/renderer.hpp>

#include <string_view>

namespace bytee::samples {

class Scene {
public:
    Scene() = default;
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;
    virtual ~Scene() = default;

    // Loads what the scene needs, once.
    [[nodiscard]] virtual core::Result<void> load(render::Assets& assets) = 0;
    // Moves on by `seconds` and describes what is seen now. `frame` is empty.
    [[nodiscard]] virtual render::Camera update(float seconds, const platform::Input& input, render::Frame& frame) = 0;
};

// The body of main(): its exit code.
[[nodiscard]] int run_sample(std::string_view title, Scene& scene, int argc, char** argv);

} // namespace bytee::samples
