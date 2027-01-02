// Surfaces that move vertices: a sea, cloth and grass. None of them is known to the library; each is a function of this
// sample. Shadows move along.

#include "flag.surface.hpp"
#include "grass.surface.hpp"
#include "loading.hpp"
#include "sample.hpp"
#include "sea.surface.hpp"

#include <bytee/math/scalar.hpp>
#include <bytee/render/color.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <random>
#include <span>
#include <utility>
#include <vector>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;

namespace {

constexpr std::array k_surfaces{surfaces::sea, surfaces::flag, surfaces::grass};
constexpr math::Vec3 k_wave_size{0.16f, 9.0f, 0.5f}; // see waves.glsl
constexpr float k_sea_level = 0.2f;
constexpr math::Vec3 k_island_size{6.0f, 1.3f, 5.0f};
constexpr int k_tuft_count = 9000;
constexpr float k_grass_reach = 0.8f; // from the top of the island to its edge; then there is sand

// Where the waves move the water that is at `rest` in a calm sea: waves_at() in waves.glsl once more.
math::Vec3 wave_offset_at(math::Vec2 rest, float time) noexcept {
    constexpr std::array k_directions{math::Vec2{0.8f, 0.6f}, math::Vec2{-0.28f, 0.96f}, math::Vec2{0.96f, -0.28f},
                                      math::Vec2{0.352f, 0.936f}};
    math::Vec3 offset;
    float height = k_wave_size.x;
    float turns = math::k_two_pi / k_wave_size.y;
    for (const math::Vec2 direction : k_directions) {
        const float phase = math::dot(direction, rest) * turns - time * k_wave_size.z * std::sqrt(9.81f * turns);
        offset += height * math::Vec3{direction.x * std::cos(phase), std::sin(phase), direction.y * std::cos(phase)};
        height *= 0.5f;
        turns *= 1.9f;
    }
    return offset;
}

// How high the sea is at a place, for what floats on it. Waves move water sideways, too: first find out which water is
// there now. Every round comes closer; after three, the height is off by 0.0002 at most.
float sea_height_at(math::Vec2 place, float time) noexcept {
    math::Vec2 rest = place;
    for (int round = 0; round < 3; ++round) {
        const math::Vec3 offset = wave_offset_at(rest, time);
        rest = place - math::Vec2{offset.x, offset.z};
    }
    return k_sea_level + wave_offset_at(rest, time).y;
}

// A few blades that lean to all sides, 1 high.
render::MeshData make_tuft() {
    render::MeshData mesh;
    for (std::uint32_t blade = 0; blade < 5; ++blade) {
        const float around = static_cast<float>(blade) * 1.3f;
        const math::Vec3 across{std::cos(around) * 0.05f, 0.0f, std::sin(around) * 0.05f};
        const math::Vec3 lean{std::sin(around) * 0.35f, 0.0f, std::cos(around) * 0.35f};
        for (const float height : {0.0f, 0.5f}) {
            const math::Vec3 middle = lean * (height * height) + math::axis::y * height;
            mesh.vertices.push_back(
                {.position = middle - across * (1.0f - height * 0.5f), .uv = {0.0f, 1.0f - height}});
            mesh.vertices.push_back(
                {.position = middle + across * (1.0f - height * 0.5f), .uv = {1.0f, 1.0f - height}});
        }
        mesh.vertices.push_back({.position = lean + math::axis::y, .uv = {0.5f, 0.0f}});
        const std::uint32_t first = blade * 5;
        for (const std::uint32_t index : {0u, 1u, 3u, 0u, 3u, 2u, 2u, 3u, 4u}) {
            mesh.indices.push_back(first + index);
        }
    }
    return mesh;
}

class IslandScene final : public bytee::samples::Scene {
private:
    render::StaticGroupId island_;
    render::MeshId sea_mesh_;
    render::MaterialId sea_;
    render::MeshId crate_mesh_;
    render::MaterialId wood_;
    float time_ = 0.0f;

public:
    std::span<const render::Surface> surfaces() const override { return k_surfaces; }

    core::Result<void> load(render::Assets& assets) override {
        bytee::samples::Loader loader{assets};
        sea_mesh_ = loader.mesh(render::make_plane({60.0f, 60.0f}, 300));
        sea_ = loader.material(
            {.base_color = render::srgb(0x0B3A4A),
             .roughness = 0.12f,
             .alpha_mode = render::AlphaMode::Transparent,
             .surface = surfaces::sea,
             .parameters = {{{k_wave_size.x, k_wave_size.y, k_wave_size.z, 0.0f}, {0.1f, 0.35f, 0.36f, k_sea_level}}},
             .max_offset = 0.5f});
        crate_mesh_ = loader.mesh(render::make_box({0.35f, 0.35f, 0.35f}));
        wood_ = loader.material({.base_color = render::srgb(0xA9793F), .roughness = 0.8f});

        island_ = loader.static_group(make_island(loader, wood_));
        return std::move(loader).result();
    }

    render::Camera update(float seconds, const bytee::platform::Input& /*input*/, render::Frame& frame) override {
        time_ += seconds;
        frame.time = time_;
        frame.sky = render::Sky{};
        frame.sun = render::Sun{.direction = {-0.7f, -0.55f, -0.45f}, .intensity = 2.0f, .shadow_distance = 50.0f};
        frame.add(island_);
        frame.add({.mesh = sea_mesh_, .material = sea_, .transform = {.translation = {0.0f, k_sea_level, 0.0f}}});
        for (const math::Vec2 place : {math::Vec2{4.5f, 5.5f}, math::Vec2{-2.0f, 7.0f}, math::Vec2{-6.8f, 3.0f}}) {
            const float height = sea_height_at(place, time_) + 0.1f; // a little more than half of it is dry
            const math::Vec2 half_step{0.5f, 0.0f};
            const float slope = sea_height_at(place + half_step, time_) - sea_height_at(place - half_step, time_);
            frame.add({.mesh = crate_mesh_,
                       .material = wood_,
                       .transform = {.translation = {place.x, height, place.y},
                                     .rotation = math::from_axis_angle(math::axis::z, slope)}});
        }
        render::Camera camera = render::camera_looking_at({-3.0f, 3.4f, 13.0f}, {0.3f, 1.6f, 0.0f});
        camera.bloom = 0.04f;
        return camera;
    }

private:
    // A hill with a flag and grass on it.
    static std::vector<render::Object> make_island(bytee::samples::Loader& loader, render::MaterialId wood) {
        const render::MeshId hill = loader.mesh(render::make_sphere(1.0f, 32, 64));
        const render::MaterialId sand = loader.material({.base_color = render::srgb(0xC8B27A), .roughness = 1.0f});
        const render::MeshId pole = loader.mesh(render::make_box({0.04f, 1.6f, 0.04f}));
        const render::MeshId cloth = loader.mesh(render::make_plane({0.9f, 0.55f}, 24));
        const render::MaterialId red = loader.material({.base_color = render::srgb(0xC23B2E),
                                                        .roughness = 0.9f,
                                                        .two_sided = true,
                                                        .surface = surfaces::flag,
                                                        .parameters = {{{0.18f, 6.0f, 5.0f, 0.0f}}},
                                                        .max_offset = 0.2f});
        std::vector<render::Object> objects = make_grass(loader);
        objects.push_back({.mesh = hill, .material = sand, .transform = {.scale = k_island_size}});
        objects.push_back({.mesh = pole, .material = wood, .transform = {.translation = {0.0f, 2.8f, 0.0f}}});
        objects.push_back({.mesh = cloth,
                           .material = red,
                           .transform = {.translation = {0.94f, 3.8f, 0.0f},
                                         .rotation = math::from_axis_angle(math::axis::x, math::k_half_pi)}});
        return objects;
    }

    static std::vector<render::Object> make_grass(bytee::samples::Loader& loader) {
        const render::MeshId tuft = loader.mesh(make_tuft());
        const render::MaterialId green =
            loader.material({.base_color = render::srgb(0x6E9440),
                             .roughness = 0.9f,
                             .two_sided = true,
                             .surface = surfaces::grass,
                             .parameters = {{{0.35f, 0.0f, 0.15f, 2.5f}}},
                             .max_offset = 0.3f}); // the largest tuft in the strongest gust

        std::mt19937 engine{5}; // NOLINT: the same grass every time
        std::uniform_real_distribution<float> fraction{0.0f, 1.0f};
        std::vector<render::Object> tufts;
        for (int i = 0; i < k_tuft_count; ++i) {
            const float around = fraction(engine) * math::k_two_pi;
            const float out = k_grass_reach * std::sqrt(fraction(engine));
            const float size = 0.25f + 0.25f * fraction(engine);
            const math::Vec3 on_sphere{std::cos(around) * out, std::sqrt(1.0f - out * out), std::sin(around) * out};
            tufts.push_back({.mesh = tuft,
                             .material = green,
                             .transform = {.translation = on_sphere * k_island_size,
                                           .rotation = math::from_axis_angle(math::axis::y, around * 7.0f),
                                           .scale = {size, size, size}}});
        }
        return tufts;
    }
};

} // namespace

int main(int argc, char** argv) {
    IslandScene scene;
    return bytee::samples::run_sample("ByteRender: an island, all of whose movement is its own", scene, argc, argv);
}
