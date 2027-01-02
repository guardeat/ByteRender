// Looks at a frame that render::save_capture() wrote: `09_capture [--capture file]`. WASD, Q and E fly, the mouse with
// its right button down turns, Shift hurries. Without a file, it first captures a small scene of its own.

#include "loading.hpp"
#include "options.hpp"
#include "sample.hpp"

#include <bytee/render/capture.hpp>
#include <bytee/render/color.hpp>

#include <array>
#include <cmath>
#include <filesystem>
#include <optional>
#include <utility>

namespace core = bytee::core;
namespace math = bytee::math;
namespace platform = bytee::platform;
namespace render = bytee::render;

namespace {

constexpr float k_speed = 3.0f;        // units per second
constexpr float k_turn_speed = 0.004f; // radians per point the mouse moves
constexpr float k_max_pitch = 1.5f;

core::Result<void> capture_small_scene(render::Assets& assets, const std::filesystem::path& file) {
    bytee::samples::Loader loader{assets};
    const render::MeshId sphere = loader.mesh(render::make_sphere(0.4f));
    const render::MeshId ground = loader.mesh(render::make_plane({10.0f, 10.0f}));
    render::Frame frame;
    frame.sun = render::Sun{};
    frame.sky = render::Sky{};
    frame.add({.mesh = ground, .material = loader.material({.base_color = {0.4f, 0.4f, 0.4f}})});
    for (int i = 0; i < 25; ++i) {
        const auto fraction = static_cast<float>(i) / 24.0f;
        frame.add(
            {.mesh = sphere,
             .material = loader.material({.base_color = {fraction, 0.4f, 1.0f - fraction}, .roughness = fraction}),
             .transform = {.translation = {static_cast<float>(i % 5) - 2.0f, 0.4f, static_cast<float>(i / 5) - 2.0f}}});
    }
    BYTEE_TRY(std::move(loader).result());
    const std::array views{render::CaptureView{.camera = render::camera_looking_at({2.0f, 3.0f, 5.0f}, {}),
                                               .picture_size = {.width = 1280, .height = 720}}};
    return render::save_capture(file, assets, frame, views);
}

class CaptureScene final : public bytee::samples::Scene {
private:
    std::optional<std::filesystem::path> file_;
    render::Capture capture_;
    render::Camera camera_;
    float yaw_ = 0.0f; // where the camera looks, in radians
    float pitch_ = 0.0f;

public:
    explicit CaptureScene(std::optional<std::filesystem::path> file)
        : file_(std::move(file)) {}

    core::Result<void> load(render::Assets& assets) override {
        if (!file_) {
            file_ = std::filesystem::temp_directory_path() / "bytee_render_sample.capture";
            BYTEE_TRY(capture_small_scene(assets, *file_));
        }
        core::Result<render::Capture> capture = render::load_capture(assets, *file_);
        if (!capture) {
            return std::move(capture).error();
        }
        capture_ = std::move(*capture);
        if (!capture_.views.empty()) {
            camera_ = capture_.views.front().camera;
        }
        const math::Vec3 forward = camera_.rotation * math::Vec3{0.0f, 0.0f, -1.0f};
        yaw_ = std::atan2(-forward.x, -forward.z);
        pitch_ = std::asin(math::clamp(forward.y, -1.0f, 1.0f));
        return {};
    }

    render::Camera update(float seconds, const platform::Input& input, render::Frame& frame) override {
        if (input.mouse.down(platform::MouseButton::Right)) {
            yaw_ -= input.mouse.motion().x * k_turn_speed;
            pitch_ = math::clamp(pitch_ - input.mouse.motion().y * k_turn_speed, -k_max_pitch, k_max_pitch);
            camera_.rotation =
                math::from_axis_angle(math::axis::y, yaw_) * math::from_axis_angle(math::axis::x, pitch_);
        }
        const auto direction = [&](platform::Key negative, platform::Key positive) {
            return (input.keyboard.down(positive) ? 1.0f : 0.0f) - (input.keyboard.down(negative) ? 1.0f : 0.0f);
        };
        using platform::Key;
        const math::Vec3 motion{direction(Key::A, Key::D), direction(Key::Q, Key::E), direction(Key::W, Key::S)};
        const float hurry = input.keyboard.down(Key::LeftShift) ? 5.0f : 1.0f;
        camera_.position += camera_.rotation * motion * (k_speed * hurry * seconds);
        frame = capture_.frame;
        return camera_;
    }
};

} // namespace

int main(int argc, char** argv) {
    const std::optional<std::string_view> file = bytee::samples::find_option(argc, argv, "--capture");
    CaptureScene scene{file ? std::optional<std::filesystem::path>{*file} : std::nullopt};
    return bytee::samples::run_sample("ByteRender: a captured frame", scene, argc, argv);
}
