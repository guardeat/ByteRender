#include "sky_cube.hpp"

#include <bytee/gpu/cube.hpp>
#include <bytee/math/scalar.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>

namespace bytee::render::detail {

namespace {

constexpr std::uint32_t k_min_size = 16;
constexpr std::uint32_t k_max_size = 2048;

math::Vec3 to_vec3(const std::array<float, 3>& axis) noexcept {
    return {axis[0], axis[1], axis[2]};
}

// The panorama's color in a direction (unit length), between its four nearest pixels.
math::Vec3 color_towards(const SkyTextureDesc& panorama, math::Vec3 direction) noexcept {
    const float across = 0.5f + std::atan2(direction.x, -direction.z) / math::k_two_pi;
    const float down = std::acos(math::clamp(direction.y, -1.0f, 1.0f)) / math::k_pi;
    const float x = across * static_cast<float>(panorama.width) - 0.5f;
    const float y = down * static_cast<float>(panorama.height) - 0.5f;
    const float left = std::floor(x);
    const float top = std::floor(y);
    const auto pixel = [&panorama](float column, float row) {
        const auto width = static_cast<std::int64_t>(panorama.width);
        const std::int64_t wrapped = (static_cast<std::int64_t>(column) + width) % width; // it goes all around
        const std::int64_t clamped =
            std::clamp<std::int64_t>(static_cast<std::int64_t>(row), 0, std::int64_t{panorama.height} - 1);
        return panorama.pixels[static_cast<std::size_t>(clamped * width + wrapped)];
    };
    return math::lerp(math::lerp(pixel(left, top), pixel(left + 1.0f, top), x - left),
                      math::lerp(pixel(left, top + 1.0f), pixel(left + 1.0f, top + 1.0f), x - left), y - top);
}

} // namespace

SkyCube to_cube(const SkyTextureDesc& desc) {
    SkyCube cube{.size = std::clamp(std::bit_floor(desc.width / 4), k_min_size, k_max_size), .pixels = {}};
    cube.pixels.reserve(std::size_t{gpu::k_cube_face_count} * cube.size * cube.size);
    const auto place = [&cube](std::uint32_t index) { // -1 to 1
        return (static_cast<float>(index) + 0.5f) / static_cast<float>(cube.size) * 2.0f - 1.0f;
    };
    for (const gpu::CubeFace face : gpu::k_cube_faces) {
        const gpu::CubeFaceAxes axes = gpu::cube_face_axes(face);
        for (std::uint32_t y = 0; y < cube.size; ++y) {
            for (std::uint32_t x = 0; x < cube.size; ++x) {
                const math::Vec3 direction =
                    to_vec3(axes.forward) + to_vec3(axes.right) * place(x) - to_vec3(axes.up) * place(y);
                const math::Vec3 color = color_towards(desc, math::normalize(direction));
                cube.pixels.push_back({to_half(color.x), to_half(color.y), to_half(color.z), to_half(1.0f)});
            }
        }
    }
    return cube;
}

std::uint16_t to_half(float value) noexcept {
    constexpr float k_largest = 65504.0f;
    constexpr float k_smallest_normal = 6.103515625e-5f; // 2^-14
    if (!(value > 0.0f)) {
        return 0;
    }
    const float clamped = math::min(value, k_largest);
    if (clamped < k_smallest_normal) {
        return static_cast<std::uint16_t>(clamped * 16777216.0f); // in steps of 2^-24
    }
    // 10 of the 23 bits after the point; the exponent counts from -15 instead of -127.
    return static_cast<std::uint16_t>((std::bit_cast<std::uint32_t>(clamped) >> 13u) - ((127u - 15u) << 10u));
}

} // namespace bytee::render::detail
