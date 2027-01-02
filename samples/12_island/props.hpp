#pragma once

#include <bytee/render/mesh.hpp>

#include <cstdint>

// What stands around on the island. Palms are k_palm_height high and lean to +x; trunk and crown belong together.

inline constexpr float k_palm_height = 6.0f;

[[nodiscard]] bytee::render::MeshData make_palm_trunk();
[[nodiscard]] bytee::render::MeshData make_palm_crown();

// About 1 in radius; another shape for every seed.
[[nodiscard]] bytee::render::MeshData make_rock(std::uint32_t seed);
