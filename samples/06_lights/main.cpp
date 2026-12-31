// A thousand lights wander over a field of pillars at night.

#include "loading.hpp"
#include "sample.hpp"

#include <bytee/math/scalar.hpp>
#include <bytee/render/color.hpp>

#include <cmath>
#include <random>
#include <utility>
#include <vector>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;

namespace {

constexpr int k_light_count = 1000;
constexpr float k_half_size = 45.0f;

struct Firefly {
    math::Vec3 home;
    math::Vec3 color;
    float phase = 0.0f;
};

class LightsScene final : public bytee::samples::Scene {
private:
    render::StaticGroupId field_;
    std::vector<Firefly> fireflies_;
    float time_ = 0.0f;

public:
    core::Result<void> load(render::Assets& assets) override {
        bytee::samples::Loader loader{assets};
        const render::MeshId ground = loader.mesh(render::make_plane({k_half_size * 2.0f, k_half_size * 2.0f}));
        const render::MeshId pillar = loader.mesh(render::make_box({0.3f, 1.2f, 0.3f}));
        const render::MaterialId floor = loader.material({.base_color = render::srgb(0x8A8F98), .roughness = 0.35f});
        const render::MaterialId stone = loader.material({.base_color = render::srgb(0xD8D4CC), .roughness = 0.7f});
        BYTEE_TRY(std::move(loader).result());

        std::vector<render::Object> objects{{.mesh = ground, .material = floor}};
        for (float z = -k_half_size + 1.5f; z < k_half_size; z += 3.0f) {
            for (float x = -k_half_size + 1.5f; x < k_half_size; x += 3.0f) {
                objects.push_back({.mesh = pillar, .material = stone, .transform = {.translation = {x, 1.2f, z}}});
            }
        }
        core::Result<render::StaticGroupId> field = assets.add_static_group(objects);
        if (!field) {
            return std::move(field).error();
        }
        field_ = *field;

        std::mt19937 engine{3}; // NOLINT: the same lights every time
        std::uniform_real_distribution<float> fraction{0.0f, 1.0f};
        for (int i = 0; i < k_light_count; ++i) {
            const float hue = fraction(engine) * math::k_two_pi;
            fireflies_.push_back({.home = {(fraction(engine) * 2.0f - 1.0f) * k_half_size, 0.4f + fraction(engine),
                                           (fraction(engine) * 2.0f - 1.0f) * k_half_size},
                                  .color = {0.55f + 0.45f * std::cos(hue), 0.55f + 0.45f * std::cos(hue - 2.1f),
                                            0.55f + 0.45f * std::cos(hue + 2.1f)},
                                  .phase = fraction(engine) * math::k_two_pi});
        }
        return {};
    }

    render::Camera update(float seconds, const bytee::platform::Input& /*input*/, render::Frame& frame) override {
        time_ += seconds;
        frame.background = {0.01f, 0.012f, 0.02f};
        frame.add(field_);
        for (const Firefly& firefly : fireflies_) {
            const float turn = time_ * 0.7f + firefly.phase;
            frame.add_light(
                render::PointLight{.position = firefly.home + math::Vec3{std::sin(turn), 0.0f, std::cos(turn)},
                                   .color = firefly.color,
                                   .range = 3.5f});
        }
        const float turn = time_ * 0.05f;
        return render::camera_looking_at({std::sin(turn) * 30.0f, 9.0f, std::cos(turn) * 30.0f}, {});
    }
};

} // namespace

int main(int argc, char** argv) {
    LightsScene scene;
    return bytee::samples::run_sample("ByteRender: a thousand lights", scene, argc, argv);
}
