#include "fly_camera.hpp"

#include <cmath>

namespace bytee::samples {

namespace {

constexpr float k_speed = 3.0f;        // units per second
constexpr float k_hurry = 5.0f;        // times as fast
constexpr float k_turn_speed = 0.002f; // radians per point the mouse moves
constexpr float k_max_pitch = 1.5f;

} // namespace

FlyCamera::FlyCamera(const render::Camera& start) noexcept
    : camera_(start) {
    const math::Vec3 forward = start.rotation * math::Vec3{0.0f, 0.0f, -1.0f};
    yaw_ = std::atan2(-forward.x, -forward.z);
    pitch_ = std::asin(math::clamp(forward.y, -1.0f, 1.0f));
}

const render::Camera& FlyCamera::update(float seconds, const platform::Input& input) noexcept {
    using platform::Key;
    yaw_ -= input.mouse.motion().x * k_turn_speed;
    pitch_ = math::clamp(pitch_ - input.mouse.motion().y * k_turn_speed, -k_max_pitch, k_max_pitch);
    camera_.rotation = math::from_axis_angle(math::axis::y, yaw_) * math::from_axis_angle(math::axis::x, pitch_);
    const auto direction = [&](Key negative, Key positive) {
        return (input.keyboard.down(positive) ? 1.0f : 0.0f) - (input.keyboard.down(negative) ? 1.0f : 0.0f);
    };
    const math::Vec3 motion{direction(Key::A, Key::D), direction(Key::Q, Key::E), direction(Key::W, Key::S)};
    const float speed = k_speed * (input.keyboard.down(Key::LeftShift) ? k_hurry : 1.0f);
    camera_.position += camera_.rotation * motion * (speed * seconds);
    return camera_;
}

} // namespace bytee::samples
