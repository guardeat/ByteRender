// The three built-in shapes in the sun.

#include "loading.hpp"
#include "sample.hpp"

#include <bytee/render/color.hpp>

#include <utility>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;

namespace {

class ShapesScene final : public bytee::samples::Scene {
private:
    render::MeshId box_;
    render::MeshId sphere_;
    render::MeshId ground_;
    render::MaterialId red_;
    render::MaterialId gold_;
    render::MaterialId grass_;
    float time_ = 0.0f;

public:
    core::Result<void> load(render::Assets& assets) override {
        bytee::samples::Loader loader{assets};
        box_ = loader.mesh(render::make_box({0.6f, 0.6f, 0.6f}));
        sphere_ = loader.mesh(render::make_sphere(0.8f, 32, 64));
        ground_ = loader.mesh(render::make_plane({6.0f, 6.0f}));
        red_ = loader.material({.base_color = render::srgb(0xD9534F), .roughness = 0.4f});
        gold_ = loader.material({.base_color = render::srgb(0xFFC457), .metallic = 1.0f, .roughness = 0.3f});
        grass_ = loader.material({.base_color = render::srgb(0x5C7F4A), .roughness = 1.0f});
        return std::move(loader).result();
    }

    render::Camera update(float seconds, const bytee::platform::Input& /*input*/, render::Frame& frame) override {
        time_ += seconds;
        frame.background = render::srgb(0x87B5E0);
        frame.sun = render::Sun{};
        frame.add({.mesh = ground_, .material = grass_});
        frame.add({.mesh = box_,
                   .material = red_,
                   .transform = {.translation = {-1.2f, 1.0f, 0.0f},
                                 .rotation = math::from_axis_angle(math::axis::y, time_)}});
        frame.add({.mesh = sphere_, .material = gold_, .transform = {.translation = {1.2f, 1.0f, 0.0f}}});
        return render::camera_looking_at({0.0f, 2.5f, 6.0f}, {0.0f, 0.8f, 0.0f});
    }
};

} // namespace

int main(int argc, char** argv) {
    ShapesScene scene;
    return bytee::samples::run_sample("ByteRender: shapes", scene, argc, argv);
}
