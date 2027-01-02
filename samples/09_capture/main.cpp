// Looks at a frame that render::save_capture() wrote: `09_capture [--capture file]`, flying through it
// (fly_camera.hpp). Without a file, it first captures a small scene of its own.

#include "fly_camera.hpp"
#include "loading.hpp"
#include "options.hpp"
#include "sample.hpp"

#include <bytee/render/capture.hpp>
#include <bytee/render/color.hpp>

#include <array>
#include <filesystem>
#include <optional>
#include <utility>

namespace core = bytee::core;
namespace math = bytee::math;
namespace platform = bytee::platform;
namespace render = bytee::render;

namespace {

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
    bytee::samples::FlyCamera camera_;

public:
    explicit CaptureScene(std::optional<std::filesystem::path> file)
        : file_(std::move(file)) {}

    bool captures_mouse() const override { return true; }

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
            camera_ = bytee::samples::FlyCamera{capture_.views.front().camera};
        }
        return {};
    }

    render::Camera update(float seconds, const platform::Input& input, render::Frame& frame) override {
        frame = capture_.frame;
        return camera_.update(seconds, input);
    }
};

} // namespace

int main(int argc, char** argv) {
    const std::optional<std::string_view> file = bytee::samples::find_option(argc, argv, "--capture");
    CaptureScene scene{file ? std::optional<std::filesystem::path>{*file} : std::nullopt};
    return bytee::samples::run_sample("ByteRender: a captured frame", scene, argc, argv);
}
