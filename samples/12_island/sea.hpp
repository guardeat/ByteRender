#pragma once

#include <bytee/math/vec.hpp>
#include <bytee/render/mesh.hpp>

// The sea around the island; its surface is sea.glsl and sea_vertex.glsl.

// Height and length of the longest wave, and how fast time goes: the first parameters of its material.
inline constexpr bytee::math::Vec3 k_wave_size{0.17f, 11.0f, 0.6f};
inline constexpr float k_max_wave_offset = 0.6f;

// Reaches to the horizon, with small cells in its middle and larger ones farther out: it belongs below the camera.
[[nodiscard]] bytee::render::MeshData make_sea();

// How high the sea is at a place, for what floats on it.
[[nodiscard]] float sea_height_at(bytee::math::Vec2 place, float time) noexcept;
