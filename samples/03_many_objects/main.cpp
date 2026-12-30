// 100,000 boxes and spheres in a wave, every one moving, each with one of 64 materials: two draw calls.

#include "loading.hpp"
#include "sample.hpp"

#include <bytee/render/color.hpp>

#include <array>
#include <cmath>
#include <utility>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;

namespace {

constexpr int k_side = 316; // squared: about 100,000
constexpr float k_spacing = 0.5f;

class ManyObjectsScene final : public bytee::samples::Scene {
private:
    render::MeshId box_;
    render::MeshId sphere_;
    std::array<render::MaterialId, 64> materials_;
    float time_ = 0.0f;

public:
    core::Result<void> load(render::Assets& assets) override {
        bytee::samples::Loader loader{assets};
        box_ = loader.mesh(render::make_box({0.17f, 0.17f, 0.17f}));
        sphere_ = loader.mesh(render::make_sphere(0.2f, 8, 12));
        for (std::size_t i = 0; i < materials_.size(); ++i) {
            const float hue = static_cast<float>(i) / static_cast<float>(materials_.size()) * math::k_two_pi;
            materials_[i] =
                loader.material({.base_color = {0.5f + 0.4f * std::cos(hue), 0.5f + 0.4f * std::cos(hue - 2.1f),
                                                0.5f + 0.4f * std::cos(hue + 2.1f)},
                                 .metallic = i % 4 == 0 ? 1.0f : 0.0f,
                                 .roughness = 0.4f});
        }
        return std::move(loader).result();
    }

    render::Camera update(float seconds, const bytee::platform::Input& /*input*/, render::Frame& frame) override {
        time_ += seconds;
        frame.background = render::srgb(0x9FB7D1);
        frame.sun = render::Sun{};
        for (int z = 0; z < k_side; ++z) {
            for (int x = 0; x < k_side; ++x) {
                frame.add(object_at(x, z));
            }
        }
        const float angle = time_ * 0.1f;
        const math::Vec3 eye{12.0f * std::sin(angle), 6.0f, 12.0f * std::cos(angle)};
        return render::camera_looking_at(eye, {-eye.x, 0.0f, -eye.z});
    }

private:
    [[nodiscard]] render::Object object_at(int x, int z) const {
        const math::Vec3 ground{(static_cast<float>(x) - k_side * 0.5f) * k_spacing, 0.0f,
                                (static_cast<float>(z) - k_side * 0.5f) * k_spacing};
        const float phase = 0.35f * math::length(ground) - 1.5f * time_;
        return {.mesh = (x + z) % 2 == 0 ? box_ : sphere_,
                .material = materials_[static_cast<std::size_t>(x * 7 + z * 13) % materials_.size()],
                .transform = {.translation = ground + math::axis::y * std::sin(phase),
                              .rotation = math::from_axis_angle(math::axis::y, phase)}};
    }
};

} // namespace

int main(int argc, char** argv) {
    ManyObjectsScene scene;
    return bytee::samples::run_sample("ByteRender: many objects", scene, argc, argv);
}
