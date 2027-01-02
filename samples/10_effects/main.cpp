// An effect of the program's own, between the scene and tone mapping: fog on the ground (fog.hpp).

#include "fog.hpp"
#include "loading.hpp"
#include "sample.hpp"

#include <bytee/render/color.hpp>

#include <array>
#include <cmath>
#include <span>
#include <utility>
#include <vector>

namespace core = bytee::core;
namespace gpu = bytee::gpu;
namespace math = bytee::math;
namespace render = bytee::render;

namespace {

class FogScene final : public bytee::samples::Scene {
private:
    Fog fog_;
    std::array<render::Effect, 1> effects_{fog_};
    render::StaticGroupId ruins_;
    float time_ = 0.0f;

public:
    core::Result<void> create(gpu::Device& device) override { return fog_.create(device); }
    void release() noexcept override { fog_.release(); }

    core::Result<void> load(render::Assets& assets) override {
        bytee::samples::Loader loader{assets};
        const render::MeshId column = loader.mesh(render::make_box({0.35f, 2.5f, 0.35f}));
        const render::MeshId beam = loader.mesh(render::make_box({0.45f, 0.2f, 2.5f}));
        const render::MeshId ground = loader.mesh(render::make_plane({200.0f, 200.0f}));
        const render::MaterialId stone = loader.material({.base_color = render::srgb(0xC9B79A), .roughness = 0.9f});
        const render::MaterialId earth = loader.material({.base_color = render::srgb(0x5F6B4A), .roughness = 1.0f});
        BYTEE_TRY(std::move(loader).result());

        std::vector<render::Object> objects{{.mesh = ground, .material = earth}};
        for (int i = 0; i < 16; ++i) {
            const float z = static_cast<float>(i) * -5.0f;
            for (const float x : {-3.0f, 3.0f}) {
                objects.push_back({.mesh = column, .material = stone, .transform = {.translation = {x, 2.5f, z}}});
                objects.push_back({.mesh = beam, .material = stone, .transform = {.translation = {x, 5.2f, z - 2.5f}}});
            }
        }
        core::Result<render::StaticGroupId> ruins = assets.add_static_group(objects);
        if (!ruins) {
            return std::move(ruins).error();
        }
        ruins_ = *ruins;
        return {};
    }

    render::Camera update(float seconds, const bytee::platform::Input& /*input*/, render::Frame& frame) override {
        time_ += seconds;
        frame.sky = render::Sky{};
        frame.sun = render::Sun{.direction = {-0.8f, -0.5f, -0.3f}, .intensity = 2.0f, .shadow_distance = 60.0f};
        frame.add(ruins_);
        return render::camera_looking_at({std::sin(time_ * 0.3f) * 1.5f, 2.2f, 7.0f}, {0.0f, 2.4f, -10.0f});
    }

    std::span<const render::Effect> effects() const override { return effects_; }
};

} // namespace

int main(int argc, char** argv) {
    FogScene scene;
    return bytee::samples::run_sample("ByteRender: an effect of one's own", scene, argc, argv);
}
