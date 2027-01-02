// Surfaces of the program's own: small functions in GLSL that decide what a material looks like. Light, shadows and
// reflections stay the library's.

#include "dissolve.surface.hpp"
#include "loading.hpp"
#include "molten.surface.hpp"
#include "sample.hpp"
#include "shield.surface.hpp"

#include <bytee/render/color.hpp>

#include <array>
#include <span>
#include <utility>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;

namespace {

constexpr std::array k_surfaces{surfaces::shield, surfaces::molten, surfaces::dissolve};

class SurfacesScene final : public bytee::samples::Scene {
private:
    struct Exhibit {
        render::MeshId mesh;
        render::MaterialId material;
        math::Vec3 place;
    };

    render::MeshId ground_;
    render::MaterialId floor_;
    std::array<Exhibit, 4> exhibits_;
    float time_ = 0.0f;

public:
    std::span<const render::Surface> surfaces() const override { return k_surfaces; }

    core::Result<void> load(render::Assets& assets) override {
        bytee::samples::Loader loader{assets};
        ground_ = loader.mesh(render::make_plane({60.0f, 60.0f}));
        floor_ = loader.material({.base_color = render::srgb(0x7C828C), .roughness = 0.5f});
        const render::MeshId ball = loader.mesh(render::make_sphere(1.0f, 48, 96));
        const render::MeshId core = loader.mesh(render::make_sphere(0.45f, 24, 48));
        const render::MeshId block = loader.mesh(render::make_box({0.8f, 1.1f, 0.8f}));
        const render::MaterialId rock = loader.material({.base_color = render::srgb(0x3A3431),
                                                         .roughness = 0.9f,
                                                         .surface = surfaces::molten,
                                                         .parameters = {{{6.0f, 1.3f, 0.15f, 1.8f}}}});
        const render::MaterialId shield = loader.material({.alpha_mode = render::AlphaMode::Transparent,
                                                           .surface = surfaces::shield,
                                                           .parameters = {{{0.15f, 0.7f, 1.6f, 2.5f}}}});
        const render::MaterialId metal =
            loader.material({.base_color = render::srgb(0xE0C070), .metallic = 1.0f, .roughness = 0.25f});
        const render::MaterialId burning = loader.material({.base_color = render::srgb(0xB9C4A0),
                                                            .alpha_mode = render::AlphaMode::Masked,
                                                            .two_sided = true,
                                                            .surface = surfaces::dissolve,
                                                            .parameters = {{{5.0f, 1.6f, 0.2f, 0.0f}}}});
        exhibits_ = {Exhibit{.mesh = ball, .material = rock, .place = {-2.8f, 1.0f, 0.0f}},
                     Exhibit{.mesh = core, .material = metal, .place = {0.0f, 1.1f, 0.0f}},
                     Exhibit{.mesh = ball, .material = shield, .place = {0.0f, 1.1f, 0.0f}},
                     Exhibit{.mesh = block, .material = burning, .place = {2.8f, 1.1f, 0.0f}}};
        return std::move(loader).result();
    }

    render::Camera update(float seconds, const bytee::platform::Input& /*input*/, render::Frame& frame) override {
        time_ += seconds;
        frame.time = time_;
        frame.sky = render::Sky{.intensity = 0.5f};
        frame.sun = render::Sun{.direction = {-0.5f, -0.9f, -0.6f}, .intensity = 1.2f};
        frame.add({.mesh = ground_, .material = floor_});
        for (const Exhibit& exhibit : exhibits_) {
            frame.add({.mesh = exhibit.mesh,
                       .material = exhibit.material,
                       .transform = {.translation = exhibit.place,
                                     .rotation = math::from_axis_angle(math::axis::y, time_ * 0.2f)}});
        }
        render::Camera camera = render::camera_looking_at({0.0f, 2.2f, 5.6f}, {0.0f, 0.8f, 0.0f});
        camera.bloom = 0.08f;
        return camera;
    }
};

} // namespace

int main(int argc, char** argv) {
    SurfacesScene scene;
    return bytee::samples::run_sample("ByteRender: surfaces of one's own", scene, argc, argv);
}
