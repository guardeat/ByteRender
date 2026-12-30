// The three built-in shapes, turning in front of the camera.

#include "sample.hpp"

#include <bytee/render/color.hpp>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;

namespace {

class ShapesScene final : public bytee::samples::Scene {
private:
    render::MeshId box_;
    render::MeshId sphere_;
    render::MeshId ground_;
    float time_ = 0.0f;

public:
    core::Result<void> load(render::Assets& assets) override {
        const auto add = [&assets](const render::MeshData& mesh, render::MeshId& id) -> core::Result<void> {
            core::Result<render::MeshId> added = assets.add_mesh(mesh);
            if (!added) {
                return std::move(added).error();
            }
            id = *added;
            return {};
        };
        BYTEE_TRY(add(render::make_box({0.6f, 0.6f, 0.6f}), box_));
        BYTEE_TRY(add(render::make_sphere(0.8f), sphere_));
        return add(render::make_plane({6.0f, 6.0f}), ground_);
    }

    render::Camera update(float seconds, const bytee::platform::Input& /*input*/, render::Frame& frame) override {
        time_ += seconds;
        frame.background = render::srgb(0x87B5E0);
        frame.add({.mesh = ground_, .tint = math::extend(render::srgb(0x5C7F4A), 1.0f)});
        frame.add(
            {.mesh = box_,
             .transform = {.translation = {-1.2f, 1.0f, 0.0f}, .rotation = math::from_axis_angle(math::axis::y, time_)},
             .tint = math::extend(render::srgb(0xD9534F), 1.0f)});
        frame.add({.mesh = sphere_,
                   .transform = {.translation = {1.2f, 1.0f, 0.0f}},
                   .tint = math::extend(render::srgb(0xFFC457), 1.0f)});
        return render::camera_looking_at({0.0f, 2.5f, 6.0f}, {0.0f, 0.8f, 0.0f});
    }
};

} // namespace

int main(int argc, char** argv) {
    ShapesScene scene;
    return bytee::samples::run_sample("ByteRender: shapes", scene, argc, argv);
}
