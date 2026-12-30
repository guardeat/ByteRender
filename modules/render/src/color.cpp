#include <bytee/render/color.hpp>

#include <cmath>

namespace bytee::render {

namespace {

// One 8-bit sRGB channel to linear (IEC 61966-2-1).
float to_linear(std::uint32_t channel) noexcept {
    const float encoded = static_cast<float>(channel) / 255.0f;
    return encoded <= 0.04045f ? encoded / 12.92f : std::pow((encoded + 0.055f) / 1.055f, 2.4f);
}

} // namespace

math::Vec3 srgb(std::uint32_t rgb) noexcept {
    return {to_linear((rgb >> 16) & 0xFFu), to_linear((rgb >> 8) & 0xFFu), to_linear(rgb & 0xFFu)};
}

} // namespace bytee::render
