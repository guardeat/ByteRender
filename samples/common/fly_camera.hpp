#pragma once

// A camera to look around with: the mouse turns it, WASD, Q and E fly, Shift hurries. A scene
// that has one captures the mouse (Scene::captures_mouse).

#include <bytee/platform/input.hpp>
#include <bytee/render/camera.hpp>

namespace bytee::samples {

class FlyCamera {
private:
    render::Camera camera_;
    float yaw_ = 0.0f; // where the camera looks, in radians
    float pitch_ = 0.0f;

public:
    FlyCamera() = default;
    explicit FlyCamera(const render::Camera& start) noexcept;

    // Moves on by `seconds`.
    const render::Camera& update(float seconds, const platform::Input& input) noexcept;
};

} // namespace bytee::samples
