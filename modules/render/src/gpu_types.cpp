#include "gpu_types.hpp"

#include <bytee/math/scalar.hpp>

#include <bit>
#include <cmath>

namespace bytee::render::detail {

namespace {

std::uint32_t to_snorm16(float value) noexcept {
    const auto rounded = static_cast<std::int16_t>(std::lround(math::clamp(value, -1.0f, 1.0f) * 32767.0f));
    return std::bit_cast<std::uint16_t>(rounded);
}

std::uint32_t to_unorm8(float value) noexcept {
    return static_cast<std::uint32_t>(math::saturate(value) * 255.0f + 0.5f);
}

} // namespace

// The sphere of directions folded onto a square: the upper half is the diamond in its middle, the lower half its
// corners.
std::uint32_t pack_normal(math::Vec3 normal) noexcept {
    const math::Vec3 size = math::abs(normal);
    const float scale = 1.0f / (size.x + size.y + size.z);
    float x = normal.x * scale;
    float y = normal.y * scale;
    if (normal.z < 0.0f) {
        const float folded_x = std::copysign(1.0f - std::abs(y), x);
        const float folded_y = std::copysign(1.0f - std::abs(x), y);
        x = folded_x;
        y = folded_y;
    }
    return to_snorm16(x) | (to_snorm16(y) << 16);
}

// Square roots keep dark tints apart in 8 bits; the shader squares them.
std::uint32_t pack_tint(math::Vec4 tint) noexcept {
    return to_unorm8(std::sqrt(math::saturate(tint.x))) | (to_unorm8(std::sqrt(math::saturate(tint.y))) << 8) |
           (to_unorm8(std::sqrt(math::saturate(tint.z))) << 16) | (to_unorm8(std::sqrt(math::saturate(tint.w))) << 24);
}

} // namespace bytee::render::detail
