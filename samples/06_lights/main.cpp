// A thousand lights wander over a field of pillars at night, and glow (bloom).

#include "loading.hpp"
#include "sample.hpp"

#include <bytee/math/scalar.hpp>
#include <bytee/render/color.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <random>
#include <utility>
#include <vector>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;

namespace {

constexpr int k_light_count = 1000;
constexpr float k_half_size = 45.0f;
constexpr std::size_t k_color_count = 12;

struct Firefly {
    math::Vec3 home;
    std::size_t color = 0; // of k_color_count
    float phase = 0.0f;
};

math::Vec3 color_of(std::size_t index) noexcept {
    const float hue = static_cast<float>(index) / k_color_count * math::k_two_pi;
    return {0.55f + 0.45f * std::cos(hue), 0.55f + 0.45f * std::cos(hue - 2.1f), 0.55f + 0.45f * std::cos(hue + 2.1f)};
}

class LightsScene final : public bytee::samples::Scene {
private:
    render::StaticGroupId field_;
    render::MeshId body_;
    std::array<render::MaterialId, k_color_count> glow_;
    std::vector<Firefly> fireflies_;
    float time_ = 0.0f;

public:
    core::Result<void> load(render::Assets& assets) override {
        bytee::samples::Loader loader{assets};
        const render::MeshId ground = loader.mesh(render::make_plane({k_half_size * 2.0f, k_half_size * 2.0f}));
        const render::MeshId pillar = loader.mesh(render::make_box({0.3f, 1.2f, 0.3f}));
        const render::MaterialId floor = loader.material({.base_color = render::srgb(0x8A8F98), .roughness = 0.35f});
        const render::MaterialId stone = loader.material({.base_color = render::srgb(0xD8D4CC), .roughness = 0.7f});
        body_ = loader.mesh(render::make_sphere(0.07f, 8, 16));
        for (std::size_t i = 0; i < k_color_count; ++i) {
            glow_[i] = loader.material({.base_color = {}, .emissive = color_of(i) * 12.0f});
        }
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
            const std::size_t color = engine() % k_color_count;
            fireflies_.push_back({.home = {(fraction(engine) * 2.0f - 1.0f) * k_half_size, 0.4f + fraction(engine),
                                           (fraction(engine) * 2.0f - 1.0f) * k_half_size},
                                  .color = color,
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
            const math::Vec3 place = firefly.home + math::Vec3{std::sin(turn), 0.0f, std::cos(turn)};
            frame.add_light(render::PointLight{.position = place, .color = color_of(firefly.color), .range = 3.5f});
            frame.add({.mesh = body_, .material = glow_[firefly.color], .transform = {.translation = place}});
        }
        const float turn = time_ * 0.05f;
        render::Camera camera = render::camera_looking_at({std::sin(turn) * 30.0f, 9.0f, std::cos(turn) * 30.0f}, {});
        camera.bloom = 0.15f;
        return camera;
    }
};

} // namespace

int main(int argc, char** argv) {
    LightsScene scene;
    return bytee::samples::run_sample("ByteRender: a thousand lights", scene, argc, argv);
}
