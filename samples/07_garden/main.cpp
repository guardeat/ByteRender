// Leaves with holes in them, cloth seen from both sides, and colored glass: masked, two-sided and transparent
// materials.

#include "loading.hpp"
#include "sample.hpp"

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

constexpr std::uint32_t k_texels = 128;
constexpr int k_leaf_count = 4000;
constexpr float k_crown_radius = 1.6f;

using Rgba = std::array<std::uint8_t, 4>;

// A pointed oval with a lighter vein; alpha 0 around it.
std::vector<Rgba> paint_leaf() {
    std::vector<Rgba> pixels;
    for (std::uint32_t y = 0; y < k_texels; ++y) {
        for (std::uint32_t x = 0; x < k_texels; ++x) {
            const float u = (static_cast<float>(x) + 0.5f) / k_texels * 2.0f - 1.0f;
            const float v = (static_cast<float>(y) + 0.5f) / k_texels;
            const float width = 0.6f * std::sin(v * math::k_pi);
            const std::uint8_t alpha = std::abs(u) < width ? 255 : 0;
            pixels.push_back(std::abs(u) < 0.04f ? Rgba{0xB4, 0xC8, 0x6E, alpha} : Rgba{0x5A, 0x96, 0x37, alpha});
        }
    }
    return pixels;
}

class GardenScene final : public bytee::samples::Scene {
private:
    render::StaticGroupId tree_;
    render::MeshId pane_;
    std::array<render::MaterialId, 5> glass_;
    float time_ = 0.0f;

public:
    core::Result<void> load(render::Assets& assets) override {
        bytee::samples::Loader loader{assets};
        const std::vector<Rgba> leaf_pixels = paint_leaf();
        const render::TextureId leaf_texture =
            loader.texture({.width = k_texels, .height = k_texels, .pixels = std::as_bytes(std::span{leaf_pixels})});
        const render::MaterialId leaf = loader.material({.base_color_texture = leaf_texture,
                                                         .roughness = 0.6f,
                                                         .alpha_mode = render::AlphaMode::Masked,
                                                         .two_sided = true});
        const render::MaterialId grass = loader.material({.base_color = render::srgb(0x7C8F5A), .roughness = 0.95f});
        const render::MaterialId bark = loader.material({.base_color = render::srgb(0x6B4F3A), .roughness = 0.9f});
        const std::array colors{0xE8503C, 0xF0B432, 0x46B464, 0x3C8CDC, 0x9650C8};
        for (std::size_t i = 0; i < glass_.size(); ++i) {
            glass_[i] = loader.material({.base_color = render::srgb(static_cast<std::uint32_t>(colors[i])),
                                         .roughness = 0.05f,
                                         .alpha_mode = render::AlphaMode::Transparent,
                                         .opacity = 0.45f});
        }
        pane_ = loader.mesh(render::make_box({0.6f, 0.9f, 0.02f}));
        std::vector<render::Object> objects = make_leaves(loader.mesh(render::make_plane({0.22f, 0.3f})), leaf);
        objects.push_back({.mesh = loader.mesh(render::make_plane({30.0f, 30.0f})), .material = grass});
        objects.push_back({.mesh = loader.mesh(render::make_box({0.12f, 1.0f, 0.12f})),
                           .material = bark,
                           .transform = {.translation = {0.0f, 1.0f, 0.0f}}});
        BYTEE_TRY(std::move(loader).result());
        core::Result<render::StaticGroupId> tree = assets.add_static_group(objects);
        if (!tree) {
            return std::move(tree).error();
        }
        tree_ = *tree;
        return {};
    }

    render::Camera update(float seconds, const bytee::platform::Input& /*input*/, render::Frame& frame) override {
        time_ += seconds;
        frame.sky = render::Sky{};
        frame.sun = render::Sun{.direction = {-0.5f, -0.9f, -0.6f}, .intensity = 1.6f, .shadow_distance = 30.0f};
        frame.add(tree_);
        for (std::size_t i = 0; i < glass_.size(); ++i) { // around the tree: some before, some behind it
            const float angle =
                time_ * 0.2f + static_cast<float>(i) * math::k_two_pi / static_cast<float>(glass_.size());
            frame.add({.mesh = pane_,
                       .material = glass_[i],
                       .transform = {.translation = {std::sin(angle) * 2.8f, 0.95f, std::cos(angle) * 2.8f},
                                     .rotation = math::from_axis_angle(math::axis::y, angle)}});
        }
        return render::camera_looking_at({0.0f, 2.0f, 8.0f}, {0.0f, 1.7f, 0.0f});
    }

private:
    static std::vector<render::Object> make_leaves(render::MeshId mesh, render::MaterialId material) {
        std::mt19937 engine{5}; // NOLINT: the same tree every time
        std::uniform_real_distribution<float> between{-1.0f, 1.0f};
        std::vector<render::Object> leaves;
        while (leaves.size() < k_leaf_count) {
            const math::Vec3 place{between(engine), between(engine), between(engine)};
            if (math::length(place) > 1.0f) {
                continue;
            }
            const math::Vec3 axis = math::normalize(place + math::Vec3{0.01f, 1.5f, 0.0f});
            leaves.push_back({.mesh = mesh,
                              .material = material,
                              .transform = {.translation = place * k_crown_radius + math::Vec3{0.0f, 3.0f, 0.0f},
                                            .rotation = math::from_axis_angle(axis, between(engine) * math::k_pi) *
                                                        math::from_axis_angle(math::axis::x, between(engine))}});
        }
        return leaves;
    }
};

} // namespace

int main(int argc, char** argv) {
    GardenScene scene;
    return bytee::samples::run_sample("ByteRender: leaves and glass", scene, argc, argv);
}
