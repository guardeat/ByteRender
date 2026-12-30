#pragma once

#include <bytee/math/vec.hpp>

#include <cstdint>

namespace bytee::render {

// Colors are linear RGB everywhere in the API. This converts the way colors are usually written down, 0xRRGGBB in sRGB
// (design tools, the web), to linear.
[[nodiscard]] math::Vec3 srgb(std::uint32_t rgb) noexcept;

} // namespace bytee::render
