// A day in twenty seconds: only the sun's direction changes. Sky, ambient light and shadows follow. Space turns
// ambient occlusion off and on: see where the spheres stand.

#include "loading.hpp"
#include "sample.hpp"

#include <bytee/math/scalar.hpp>
#include <bytee/render/color.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <utility>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;

namespace {

constexpr float k_seconds_per_day = 20.0f;

class DayScene final : public bytee::samples::Scene {
private:
    render::MeshId ground_;
    render::MeshId pillar_;
    render::MeshId ball_;
    render::MaterialId sand_;
    render::MaterialId stone_;
    std::array<render::MaterialId, 5> metals_; // from a mirror to matte
    float time_ = 0.0f;
    bool occlusion_ = true;

public:
    core::Result<void> load(render::Assets& assets) override {
        bytee::samples::Loader loader{assets};
        ground_ = loader.mesh(render::make_plane({400.0f, 400.0f}));
        pillar_ = loader.mesh(render::make_box({0.4f, 2.0f, 0.4f}));
        ball_ = loader.mesh(render::make_sphere(0.7f, 32, 64));
        sand_ = loader.material({.base_color = render::srgb(0xB8A888), .roughness = 1.0f});
        stone_ = loader.material({.base_color = render::srgb(0xD8D4CC), .roughness = 0.8f});
        for (std::size_t i = 0; i < metals_.size(); ++i) {
            metals_[i] = loader.material({.base_color = render::srgb(0xE8E8E8),
                                          .metallic = 1.0f,
                                          .roughness = static_cast<float>(i) / static_cast<float>(metals_.size())});
        }
        return std::move(loader).result();
    }

    render::Camera update(float seconds, const bytee::platform::Input& input, render::Frame& frame) override {
        time_ += seconds;
        if (input.keyboard.pressed(bytee::platform::Key::Space)) {
            occlusion_ = !occlusion_;
        }
        const float turn = time_ / k_seconds_per_day * math::k_two_pi; // begins at sunrise, on the right
        const math::Vec3 to_sun{std::cos(turn), std::sin(turn) * 0.9f, -0.5f};
        frame.sun = render::Sun{.direction = -to_sun};
        frame.sky = render::Sky{};
        frame.add({.mesh = ground_, .material = sand_});
        for (int i = -3; i <= 3; ++i) {
            const float x = static_cast<float>(i) * 3.0f;
            frame.add({.mesh = pillar_, .material = stone_, .transform = {.translation = {x, 2.0f, -6.0f}}});
        }
        for (std::size_t i = 0; i < metals_.size(); ++i) {
            const float x = (static_cast<float>(i) - 2.0f) * 1.8f;
            frame.add({.mesh = ball_, .material = metals_[i], .transform = {.translation = {x, 0.7f, 0.0f}}});
        }
        render::Camera camera = render::camera_looking_at({0.0f, 2.2f, 8.0f}, {0.0f, 2.0f, 0.0f});
        camera.ambient_occlusion = occlusion_ ? 1.0f : 0.0f;
        return camera;
    }
};

} // namespace

int main(int argc, char** argv) {
    DayScene scene;
    return bytee::samples::run_sample("ByteRender: a day", scene, argc, argv);
}
