// A model from a glTF file, turning under the sun: `08_model [--model file.glb]`. Sized and placed to fill the picture.

#include "sample.hpp"

#include <bytee/render/gltf/model.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;

namespace {

class ModelScene final : public bytee::samples::Scene {
private:
    std::filesystem::path file_;
    render::gltf::Model model_;
    render::MeshId ground_;
    render::MaterialId ground_material_;
    math::Transform to_unit_size_; // the model, 2 units tall or wide, standing on the ground
    float time_ = 0.0f;

public:
    explicit ModelScene(std::filesystem::path file)
        : file_(std::move(file)) {}

    core::Result<void> load(render::Assets& assets) override {
        core::Result<render::gltf::Model> model = render::gltf::load_model(assets, file_);
        if (!model) {
            return std::move(model).error();
        }
        model_ = std::move(*model);
        const math::Vec3 low = model_.bounds.low;
        const math::Vec3 high = model_.bounds.high;
        const float scale = 2.0f / std::max({high.x - low.x, high.y - low.y, high.z - low.z});
        const math::Vec3 foot{(low.x + high.x) * 0.5f, low.y, (low.z + high.z) * 0.5f};
        to_unit_size_ = {.translation = foot * -scale, .scale = {scale, scale, scale}};
        const core::Result<render::MeshId> ground = assets.add_mesh(render::make_plane({20.0f, 20.0f}));
        if (!ground) {
            return ground.error();
        }
        ground_ = *ground;
        const auto material = assets.add_material({.base_color = {0.35f, 0.34f, 0.32f}, .roughness = 0.9f});
        if (!material) {
            return material.error();
        }
        ground_material_ = *material;
        return {};
    }

    render::Camera update(float seconds, const bytee::platform::Input& /*input*/, render::Frame& frame) override {
        time_ += seconds;
        frame.sky = render::Sky{};
        frame.sun = render::Sun{.direction = {-0.6f, -0.7f, -0.5f}, .intensity = 1.5f, .shadow_distance = 20.0f};
        frame.add({.mesh = ground_, .material = ground_material_});
        const math::Transform turn{.rotation = math::from_axis_angle(math::axis::y, time_ * 0.4f)};
        render::gltf::add_model(frame, model_, turn * to_unit_size_);
        return render::camera_looking_at({0.0f, 1.4f, 4.0f}, {0.0f, 0.9f, 0.0f});
    }
};

} // namespace

int main(int argc, char** argv) {
    std::filesystem::path file = SAMPLE_MODEL;
    std::vector<char*> arguments{argv, argv + argc};
    for (std::size_t i = 1; i + 1 < arguments.size(); ++i) {
        if (std::string_view{arguments[i]} == "--model") {
            file = arguments[i + 1];
            arguments.erase(arguments.begin() + static_cast<std::ptrdiff_t>(i),
                            arguments.begin() + static_cast<std::ptrdiff_t>(i) + 2);
            break;
        }
    }
    ModelScene scene{file};
    return bytee::samples::run_sample("ByteRender: a model", scene, static_cast<int>(arguments.size()),
                                      arguments.data());
}
