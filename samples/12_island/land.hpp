#pragma once

#include <bytee/math/vec.hpp>
#include <bytee/render/mesh.hpp>

// The island: a beach, and hills behind it.

// From here on, there is grass.
inline constexpr float k_grass_height = 1.1f;
// Nothing of it that is above the sea is farther from the middle.
inline constexpr float k_land_reach = 80.0f;

// How high the land is, below the sea too; the calm sea is at 0. land.glsl computes the same.
[[nodiscard]] float land_height_at(bytee::math::Vec2 place) noexcept;

[[nodiscard]] bytee::render::MeshData make_land();
