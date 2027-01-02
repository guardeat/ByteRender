// A hall at night. A lantern swings, and the bars around it throw shadows everywhere; two fires flicker, and someone
// looks for something with a flashlight. Space turns the shadows of the lights off and on.

#include "loading.hpp"
#include "sample.hpp"

#include <bytee/math/scalar.hpp>
#include <bytee/render/color.hpp>

#include <array>
#include <cmath>
#include <utility>
#include <vector>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;

namespace {

constexpr float k_half_width = 9.0f;
constexpr float k_height = 6.0f;
constexpr float k_chain = 2.6f;
constexpr int k_bars = 8;

// Between 0.8 and 1.2, like a flame.
float flicker(float time) noexcept {
    return 1.0f + 0.1f * std::sin(time * 9.0f) + 0.06f * std::sin(time * 23.0f) + 0.04f * std::sin(time * 41.0f);
}

class LampsScene final : public bytee::samples::Scene {
private:
    render::StaticGroupId hall_;
    render::MeshId bulb_;
    render::MeshId bar_;
    render::MeshId lid_;
    render::MeshId chain_;
    render::MaterialId iron_;
    render::MaterialId glow_;
    render::MaterialId fire_;
    float time_ = 0.0f;
    bool shadows_ = true;

public:
    core::Result<void> load(render::Assets& assets) override {
        bytee::samples::Loader loader{assets};
        bulb_ = loader.mesh(render::make_sphere(0.09f));
        bar_ = loader.mesh(render::make_box({0.012f, 0.2f, 0.012f}));
        lid_ = loader.mesh(render::make_box({0.2f, 0.02f, 0.2f}));
        chain_ = loader.mesh(render::make_box({0.01f, 0.5f * k_chain, 0.01f}));
        iron_ = loader.material({.base_color = render::srgb(0x2B2B2E), .metallic = 0.6f, .roughness = 0.5f});
        glow_ = loader.material({.base_color = {}, .emissive = math::Vec3{1.0f, 0.72f, 0.4f} * 9.0f});
        fire_ = loader.material({.base_color = {}, .emissive = math::Vec3{1.0f, 0.3f, 0.06f} * 9.0f});

        const render::MaterialId stone = loader.material({.base_color = render::srgb(0xB9AE9C), .roughness = 0.9f});
        const render::MaterialId tiles = loader.material({.base_color = render::srgb(0x8E8375), .roughness = 0.55f});
        const render::MaterialId wood = loader.material({.base_color = render::srgb(0x9A6A3C), .roughness = 0.8f});
        const render::MeshId floor = loader.mesh(render::make_box({k_half_width, 0.1f, k_half_width}));
        const render::MeshId wall = loader.mesh(render::make_box({k_half_width, 0.5f * k_height, 0.2f}));
        const render::MeshId pillar = loader.mesh(render::make_box({0.3f, 0.5f * k_height, 0.3f}));
        const render::MeshId foot = loader.mesh(render::make_box({0.45f, 0.2f, 0.45f}));
        const render::MeshId crate = loader.mesh(render::make_box({0.45f, 0.45f, 0.45f}));
        const render::MeshId ball = loader.mesh(render::make_sphere(0.5f));

        std::vector<render::Object> objects{
            {.mesh = floor, .material = tiles, .transform = {.translation = {0.0f, -0.1f, 0.0f}}},
            {.mesh = wall, .material = stone, .transform = {.translation = {0.0f, 0.5f * k_height, -k_half_width}}}};
        for (const float side : {-1.0f, 1.0f}) {
            objects.push_back({.mesh = wall,
                               .material = stone,
                               .transform = {.translation = {side * k_half_width, 0.5f * k_height, 0.0f},
                                             .rotation = math::from_axis_angle(math::axis::y, math::k_half_pi)}});
            for (const float z : {-5.0f, -1.0f, 3.0f}) {
                objects.push_back({.mesh = pillar,
                                   .material = stone,
                                   .transform = {.translation = {side * 4.5f, 0.5f * k_height, z}}});
                objects.push_back(
                    {.mesh = foot, .material = stone, .transform = {.translation = {side * 4.5f, 0.2f, z}}});
            }
        }
        struct Place {
            math::Vec3 position;
            float turn = 0.0f;
        };
        for (const Place& place : {Place{{-2.2f, 0.45f, -3.6f}, 0.3f}, Place{{-1.2f, 0.45f, -4.1f}, 0.1f},
                                   Place{{-1.8f, 1.35f, -3.8f}, 0.7f}, Place{{2.4f, 0.45f, 1.2f}, 0.5f}}) {
            objects.push_back({.mesh = crate,
                               .material = wood,
                               .transform = {.translation = place.position,
                                             .rotation = math::from_axis_angle(math::axis::y, place.turn)}});
        }
        objects.push_back({.mesh = ball, .material = stone, .transform = {.translation = {1.6f, 0.5f, -2.6f}}});
        hall_ = loader.static_group(objects);
        return std::move(loader).result();
    }

    render::Camera update(float seconds, const bytee::platform::Input& input, render::Frame& frame) override {
        time_ += seconds;
        if (input.keyboard.pressed(bytee::platform::Key::Space)) {
            shadows_ = !shadows_;
        }
        frame.background = {0.012f, 0.014f, 0.022f};
        frame.add(hall_);
        add_lantern(frame);
        add_fire(frame, {-3.9f, 2.6f, -5.0f}, 0.0f);
        add_fire(frame, {3.9f, 2.6f, -5.0f}, 3.0f);
        frame.add_light(render::SpotLight{.position = {5.5f, 1.7f, 7.5f},
                                          .direction = {-0.9f + 0.5f * std::sin(time_ * 0.5f), -0.12f, -1.2f},
                                          .color = {0.75f, 0.87f, 1.0f},
                                          .intensity = 45.0f,
                                          .range = 25.0f,
                                          .inner_angle = 0.12f,
                                          .outer_angle = 0.3f,
                                          .casts_shadows = shadows_});
        const float turn = 0.35f * std::sin(time_ * 0.13f);
        render::Camera camera =
            render::camera_looking_at({std::sin(turn) * 12.0f, 4.2f, std::cos(turn) * 12.0f}, {0.0f, 1.6f, -2.0f});
        camera.bloom = 0.1f;
        return camera;
    }

private:
    void add_lantern(render::Frame& frame) const {
        const math::Quat swing = math::from_axis_angle(math::axis::z, 0.45f * std::sin(time_ * 1.5f)) *
                                 math::from_axis_angle(math::axis::x, 0.2f * std::sin(time_ * 1.1f));
        const math::Vec3 hook{0.0f, k_height, -1.5f};
        const auto hang = [&](render::MeshId mesh, render::MaterialId material, math::Vec3 below) {
            frame.add({.mesh = mesh,
                       .material = material,
                       .transform = {.translation = hook + swing * below, .rotation = swing}});
        };
        const math::Vec3 middle{0.0f, -k_chain - 0.22f, 0.0f};
        hang(chain_, iron_, {0.0f, -0.5f * k_chain, 0.0f});
        hang(bulb_, glow_, middle);
        hang(lid_, iron_, middle + math::Vec3{0.0f, 0.2f, 0.0f});
        for (int i = 0; i < k_bars; ++i) {
            const float angle = static_cast<float>(i) * math::k_two_pi / static_cast<float>(k_bars);
            hang(bar_, iron_, middle + math::Vec3{0.18f * std::cos(angle), 0.0f, 0.18f * std::sin(angle)});
        }
        frame.add_light(render::PointLight{.position = hook + swing * middle,
                                           .color = {1.0f, 0.78f, 0.5f},
                                           .intensity = 7.0f,
                                           .range = 16.0f,
                                           .casts_shadows = shadows_}); // the bulb ends before shadow_start
    }

    void add_fire(render::Frame& frame, math::Vec3 place, float phase) const {
        frame.add({.mesh = bulb_, .material = fire_, .transform = {.translation = place}});
        frame.add_light(render::PointLight{.position = place,
                                           .color = {1.0f, 0.42f, 0.14f},
                                           .intensity = 2.2f * flicker(time_ + phase),
                                           .range = 7.0f,
                                           .casts_shadows = shadows_});
    }
};

} // namespace

int main(int argc, char** argv) {
    LampsScene scene;
    return bytee::samples::run_sample("ByteRender: lamps and their shadows", scene, argc, argv);
}
