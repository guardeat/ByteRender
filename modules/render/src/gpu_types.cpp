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
std::uint32_t pack_direction(math::Vec3 direction) noexcept {
    const math::Vec3 size = math::abs(direction);
    const float scale = 1.0f / (size.x + size.y + size.z);
    float x = direction.x * scale;
    float y = direction.y * scale;
    if (direction.z < 0.0f) {
        const float folded_x = std::copysign(1.0f - std::abs(y), x);
        const float folded_y = std::copysign(1.0f - std::abs(x), y);
        x = folded_x;
        y = folded_y;
    }
    return to_snorm16(x) | (to_snorm16(y) << 16);
}

std::uint32_t pack_tangent(math::Vec4 tangent) noexcept {
    constexpr std::uint32_t k_turned = 1u << 16; // the lowest bit of the second number: half of its rounding error
    const std::uint32_t direction = pack_direction({tangent.x, tangent.y, tangent.z});
    return tangent.w < 0.0f ? direction | k_turned : direction & ~k_turned;
}

// Square roots keep dark tints apart in 8 bits; the shader squares them.
std::uint32_t pack_tint(math::Vec4 tint) noexcept {
    return to_unorm8(std::sqrt(math::saturate(tint.x))) | (to_unorm8(std::sqrt(math::saturate(tint.y))) << 8) |
           (to_unorm8(std::sqrt(math::saturate(tint.z))) << 16) | (to_unorm8(std::sqrt(math::saturate(tint.w))) << 24);
}

GpuJoint to_gpu(const math::Mat4& joint) noexcept {
    const auto& [x, y, z, w] = joint.columns;
    return {.rows = {math::Vec4{x.x, y.x, z.x, w.x}, math::Vec4{x.y, y.y, z.y, w.y}, math::Vec4{x.z, y.z, z.z, w.z}}};
}

GpuInstance to_instance(const Object& object, std::uint32_t material_slot) noexcept {
    return {.transform = object.transform, .material = material_slot, .tint = pack_tint(object.tint)};
}

} // namespace bytee::render::detail
