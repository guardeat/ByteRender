#pragma once

// Data the shaders read, as they read it: shaders/scene.glsl declares the same structs (scalar layout).

#include <bytee/math/mat.hpp>
#include <bytee/math/transform.hpp>
#include <bytee/math/vec.hpp>

#include <cstdint>

namespace bytee::render::detail {

// Everything of a vertex but its position.
struct GpuVertexAttributes {
    std::uint32_t normal = 0; // octahedral, 2 x 16 bits
    math::Vec2 uv;
};
static_assert(sizeof(GpuVertexAttributes) == 12);

struct GpuInstance {
    math::Transform transform;
    std::uint32_t material = 0;
    std::uint32_t tint = 0; // square roots, 4 x 8 bits
};
static_assert(sizeof(GpuInstance) == 48);

// What a picture's passes share.
struct GpuView {
    math::Mat4 view_projection;
    std::uint64_t instances = 0; // device addresses
};

struct GpuDraw { // push constants
    std::uint64_t view = 0;
    std::uint64_t positions = 0;
    std::uint64_t attributes = 0;
};

[[nodiscard]] std::uint32_t pack_normal(math::Vec3 normal) noexcept; // unit length
[[nodiscard]] std::uint32_t pack_tint(math::Vec4 tint) noexcept;     // clamped to 0..1

} // namespace bytee::render::detail
