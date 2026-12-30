// Spheres from rough to smooth (left to right), not metallic (below) and metallic (above). The third row has textures:
// a checkered base color and a normal map of small bumps.

#include "loading.hpp"
#include "sample.hpp"

#include <bytee/render/color.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

namespace core = bytee::core;
namespace math = bytee::math;
namespace render = bytee::render;

namespace {

constexpr std::size_t k_columns = 7;
constexpr std::uint32_t k_texels = 256;

using Rgba = std::array<std::uint8_t, 4>;

// Calls function(u, v) for every texel; it returns the color.
template <class Function_>
std::vector<Rgba> paint(Function_ function) {
    std::vector<Rgba> pixels;
    pixels.reserve(std::size_t{k_texels} * k_texels);
    for (std::uint32_t y = 0; y < k_texels; ++y) {
        for (std::uint32_t x = 0; x < k_texels; ++x) {
            pixels.push_back(
                function((static_cast<float>(x) + 0.5f) / k_texels, (static_cast<float>(y) + 0.5f) / k_texels));
        }
    }
    return pixels;
}

std::uint8_t to_byte(float signed_fraction) {
    return static_cast<std::uint8_t>(std::lround((signed_fraction * 0.5f + 0.5f) * 255.0f));
}

std::vector<Rgba> paint_checker() {
    return paint([](float u, float v) {
        const bool light = (static_cast<int>(u * 16.0f) + static_cast<int>(v * 8.0f)) % 2 == 0;
        return light ? Rgba{0xF0, 0xE6, 0xD2, 0xFF} : Rgba{0x3C, 0x64, 0x78, 0xFF};
    });
}

std::vector<Rgba> paint_bumps() {
    return paint([](float u, float v) {
        const float slope_u = 0.5f * std::sin(u * 24.0f * math::k_two_pi);
        const float slope_v = 0.5f * std::sin(v * 12.0f * math::k_two_pi);
        const math::Vec3 normal = math::normalize(math::Vec3{slope_u, slope_v, 1.0f});
        return Rgba{to_byte(normal.x), to_byte(normal.y), to_byte(normal.z), 0xFF};
    });
}

class MaterialsScene final : public bytee::samples::Scene {
private:
    using Row = std::array<render::MaterialId, k_columns>;

    render::MeshId sphere_;
    std::array<Row, 3> rows_;
    float time_ = 0.0f;

public:
    core::Result<void> load(render::Assets& assets) override {
        bytee::samples::Loader loader{assets};
        sphere_ = loader.mesh(render::make_sphere(0.45f, 48, 96));
        const render::TextureId checker = loader.texture(describe(paint_checker(), render::TextureContent::Color));
        const render::TextureId bumps = loader.texture(describe(paint_bumps(), render::TextureContent::Data));
        for (std::size_t i = 0; i < k_columns; ++i) {
            const float roughness = 1.0f - static_cast<float>(i) / (k_columns - 1);
            rows_[0][i] = loader.material({.base_color = render::srgb(0xC8463C), .roughness = roughness});
            rows_[1][i] =
                loader.material({.base_color = render::srgb(0xFFC457), .metallic = 1.0f, .roughness = roughness});
            rows_[2][i] =
                loader.material({.base_color_texture = checker, .roughness = roughness, .normal_texture = bumps});
        }
        return std::move(loader).result();
    }

    render::Camera update(float seconds, const bytee::platform::Input& /*input*/, render::Frame& frame) override {
        time_ += seconds;
        frame.background = render::srgb(0x707A88);
        frame.sun = render::Sun{.direction = {std::sin(time_ * 0.5f), -0.8f, -1.0f}, .intensity = 1.5f};
        for (std::size_t row = 0; row < rows_.size(); ++row) {
            for (std::size_t i = 0; i < k_columns; ++i) {
                const math::Vec3 place{static_cast<float>(i) - (k_columns - 1) * 0.5f, static_cast<float>(row) - 1.0f,
                                       0.0f};
                frame.add({.mesh = sphere_, .material = rows_[row][i], .transform = {.translation = place}});
            }
        }
        return {.position = {0.0f, 0.0f, 5.5f}, .vertical_fov = math::radians(40.0f)};
    }

private:
    // The pixels live until the end of the full expression: long enough for add_texture().
    static render::TextureDesc describe(std::span<const Rgba> pixels, render::TextureContent content) {
        return {.width = k_texels, .height = k_texels, .pixels = std::as_bytes(pixels), .content = content};
    }
};

} // namespace

int main(int argc, char** argv) {
    MaterialsScene scene;
    return bytee::samples::run_sample("ByteRender: materials", scene, argc, argv);
}
