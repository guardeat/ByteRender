// An island whose movement is all its own: a sea, grass, palms and a flag, each with a function of this sample that
// moves its vertices. None of them is known to the library. A million tufts of grass, simpler where they are far away
// (grass.hpp). Look around with the mouse and fly: see fly_camera.hpp.

#include "flag.surface.hpp"
#include "fly_camera.hpp"
#include "grass.hpp"
#include "grass.surface.hpp"
#include "ground.surface.hpp"
#include "land.hpp"
#include "loading.hpp"
#include "painted_sky.hpp"
#include "palm.surface.hpp"
#include "props.hpp"
#include "sample.hpp"
#include "sea.hpp"
#include "sea.surface.hpp"

#include <bytee/math/scalar.hpp>
#include <bytee/render/color.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <span>
#include <utility>
#include <vector>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;

namespace {

constexpr std::array k_surfaces{surfaces::ground, surfaces::sea, surfaces::flag, surfaces::grass, surfaces::palm};
const math::Vec3 k_to_sun = math::normalize(math::Vec3{-0.55f, 0.62f, -0.6f});
constexpr math::Vec2 k_flag_place{2.0f, -4.0f};
constexpr float k_eye_height = 0.5f; // the camera does not go lower, above land and sea

math::Vec3 on_land(math::Vec2 place, float above = 0.0f) noexcept {
    return {place.x, land_height_at(place) + above, place.y};
}

class IslandScene final : public bytee::samples::Scene {
private:
    render::Assets* assets_ = nullptr; // the renderer's, from load() on
    Grass grass_;
    render::StaticGroupId island_;
    render::MeshId sea_mesh_;
    render::MaterialId sea_;
    render::MeshId crate_;
    render::MaterialId wood_;
    render::SkyTextureId sky_;
    float time_ = 0.0f;
    bytee::samples::FlyCamera camera_{render::camera_looking_at({14.0f, 2.4f, 76.0f}, {-6.0f, 3.5f, 30.0f})};

public:
    std::span<const render::Surface> surfaces() const override { return k_surfaces; }
    bool captures_mouse() const override { return true; }

    core::Result<void> load(render::Assets& assets) override {
        assets_ = &assets;
        const PaintedSky painted = paint_sky(k_to_sun);
        const core::Result<render::SkyTextureId> sky =
            assets.add_sky_texture({.width = painted.width, .height = painted.height, .pixels = painted.pixels});
        if (!sky) {
            return sky.error();
        }
        sky_ = *sky;

        bytee::samples::Loader loader{assets};
        sea_mesh_ = loader.mesh(make_sea());
        sea_ = loader.material({.base_color = render::srgb(0x0A5C86),
                                .roughness = 0.12f,
                                .alpha_mode = render::AlphaMode::Transparent,
                                .surface = surfaces::sea,
                                .parameters = {{math::extend(k_wave_size, 0.0f), {0.06f, 0.62f, 0.6f, 0.0f}}},
                                .max_offset = k_max_wave_offset});
        crate_ = loader.mesh(render::make_box({0.35f, 0.35f, 0.35f}));
        wood_ = loader.material({.base_color = render::srgb(0xB57B45), .roughness = 0.8f});
        grass_.load(loader);
        std::vector<render::Object> objects;
        add_land_and_flag(loader, objects);
        add_palms(loader, objects);
        add_rocks(loader, objects);
        island_ = loader.static_group(objects);
        return std::move(loader).result();
    }

    render::Camera update(float seconds, const bytee::platform::Input& input, render::Frame& frame) override {
        time_ += seconds;
        frame.time = time_;
        frame.sky = render::Sky{.texture = sky_};
        frame.sun = render::Sun{
            .direction = -k_to_sun, .color = {1.0f, 0.93f, 0.8f}, .intensity = 1.6f, .shadow_distance = 70.0f};

        render::Camera camera = camera_.update(seconds, input);
        const math::Vec2 place{camera.position.x, camera.position.z};
        camera.position.y = math::max(camera.position.y, math::max(land_height_at(place), 0.0f) + k_eye_height);
        camera.bloom = 0.05f;

        frame.add(island_);
        grass_.add_to(frame, *assets_, camera.position);
        frame.add({.mesh = sea_mesh_, .material = sea_, .transform = {.translation = {place.x, 0.0f, place.y}}});
        add_crates(frame);
        return camera;
    }

private:
    // They float on the waves.
    void add_crates(render::Frame& frame) const {
        for (const math::Vec2 at : {math::Vec2{-6.0f, 62.0f}, math::Vec2{3.0f, 66.0f}, math::Vec2{-19.0f, 61.0f}}) {
            const math::Vec2 half_step{0.5f, 0.0f};
            const float slope = sea_height_at(at + half_step, time_) - sea_height_at(at - half_step, time_);
            frame.add({.mesh = crate_,
                       .material = wood_,
                       .transform = {.translation = {at.x, sea_height_at(at, time_) + 0.08f, at.y},
                                     .rotation = math::from_axis_angle(math::axis::z, slope) *
                                                 math::from_axis_angle(math::axis::y, at.x)}});
        }
    }

    void add_land_and_flag(bytee::samples::Loader& loader, std::vector<render::Object>& objects) const {
        const render::MaterialId ground =
            loader.material({.base_color = render::srgb(0xF0D9A0),
                             .surface = surfaces::ground,
                             .parameters = {{math::extend(render::srgb(0x5E8A2C), k_grass_height)}}});
        objects.push_back({.mesh = loader.mesh(make_land()), .material = ground});
        objects.push_back({.mesh = loader.mesh(render::make_box({0.04f, 1.8f, 0.04f})),
                           .material = wood_,
                           .transform = {.translation = on_land(k_flag_place, 1.7f)}});
        const render::MaterialId red = loader.material({.base_color = render::srgb(0xE0483A),
                                                        .roughness = 0.9f,
                                                        .two_sided = true,
                                                        .surface = surfaces::flag,
                                                        .parameters = {{{0.18f, 6.0f, 5.0f, 0.0f}}},
                                                        .max_offset = 0.2f});
        objects.push_back({.mesh = loader.mesh(render::make_plane({0.9f, 0.55f}, 24)),
                           .material = red,
                           .transform = {.translation = on_land(k_flag_place, 2.9f) + math::axis::x * 0.94f,
                                         .rotation = math::from_axis_angle(math::axis::x, math::k_half_pi)}});
    }

    static void add_palms(bytee::samples::Loader& loader, std::vector<render::Object>& objects) {
        const std::array<math::Vec4, 4> wind{{{0.35f, 0.0f, 0.15f, k_palm_height}}};
        const render::MeshId trunk = loader.mesh(make_palm_trunk());
        const render::MeshId crown = loader.mesh(make_palm_crown());
        const render::MaterialId bark = loader.material({.base_color = render::srgb(0xA98458),
                                                         .roughness = 0.95f,
                                                         .surface = surfaces::palm,
                                                         .parameters = wind,
                                                         .max_offset = 0.7f});
        const render::MaterialId leaf = loader.material({.base_color = render::srgb(0x62A836),
                                                         .roughness = 0.6f,
                                                         .two_sided = true,
                                                         .surface = surfaces::palm,
                                                         .parameters = wind,
                                                         .max_offset = 0.7f});
        std::mt19937 engine{11}; // NOLINT: the same trees every time
        std::uniform_real_distribution<float> fraction{0.0f, 1.0f};
        for (int planted = 0; planted < 46;) {
            const math::Vec2 place{(fraction(engine) * 2.0f - 1.0f) * k_land_reach,
                                   (fraction(engine) * 2.0f - 1.0f) * k_land_reach};
            const float height = land_height_at(place);
            if (height < 0.7f || height > 2.3f) { // behind the beach
                continue;
            }
            const float size = 0.8f + 0.5f * fraction(engine);
            const math::Transform transform{.translation = on_land(place, -0.1f),
                                            .rotation =
                                                math::from_axis_angle(math::axis::y, fraction(engine) * math::k_two_pi),
                                            .scale = {size, size, size}};
            const float light = 0.75f + 0.25f * fraction(engine);
            objects.push_back({.mesh = trunk, .material = bark, .transform = transform});
            objects.push_back(
                {.mesh = crown, .material = leaf, .transform = transform, .tint = {light, light, light, 1.0f}});
            ++planted;
        }
    }

    static void add_rocks(bytee::samples::Loader& loader, std::vector<render::Object>& objects) {
        std::array<render::MeshId, 4> shapes;
        for (std::size_t i = 0; i < shapes.size(); ++i) {
            shapes[i] = loader.mesh(make_rock(static_cast<std::uint32_t>(i)));
        }
        const render::MaterialId stone = loader.material({.base_color = render::srgb(0xA9A39A), .roughness = 0.9f});
        std::mt19937 engine{3}; // NOLINT: the same rocks every time
        std::uniform_real_distribution<float> fraction{0.0f, 1.0f};
        for (int placed = 0; placed < 90;) {
            const math::Vec2 place{(fraction(engine) * 2.0f - 1.0f) * k_land_reach,
                                   (fraction(engine) * 2.0f - 1.0f) * k_land_reach};
            const float height = land_height_at(place);
            if (height < -1.0f || (height > 0.9f && fraction(engine) > 0.04f)) { // most of them at the shore
                continue;
            }
            const float chance = fraction(engine);
            const float size = 0.2f + 1.3f * chance * chance * chance;
            objects.push_back({.mesh = shapes[static_cast<std::size_t>(placed) % shapes.size()],
                               .material = stone,
                               .transform = {.translation = on_land(place, size * 0.15f),
                                             .rotation = math::from_axis_angle(math::axis::y, chance * 40.0f),
                                             .scale = {size, size * 0.8f, size}}});
            ++placed;
        }
    }
};

} // namespace

int main(int argc, char** argv) {
    IslandScene scene;
    return bytee::samples::run_sample("ByteRender: an island, all of whose movement is its own", scene, argc, argv);
}
