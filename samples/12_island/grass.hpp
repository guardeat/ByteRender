#pragma once

#include "loading.hpp"

#include <bytee/math/vec.hpp>
#include <bytee/render/frame.hpp>
#include <bytee/render/material.hpp>

#include <array>
#include <cstddef>
#include <vector>

// A million tufts of grass. Drawn as they are, most would be smaller than a pixel: the field is divided into patches,
// and each is there several times, the farther away the simpler. Every frame shows the one that is good enough. Tufts
// change slowly into the simpler ones while the camera moves away (grass_vertex.glsl).
class Grass {
private:
    static constexpr std::size_t k_level_count = 4;
    struct Patch {
        bytee::math::Vec3 middle;
        float radius = 0.0f;                                            // no tuft is farther from the middle
        std::array<bytee::render::StaticGroupId, k_level_count> levels; // from the finest to the simplest
    };
    struct Material { // of a level
        bytee::render::MaterialDesc desc;
        bytee::render::MaterialId id;
    };
    std::vector<Patch> patches_;
    std::array<Material, k_level_count> materials_;

public:
    void load(bytee::samples::Loader& loader);
    // Call it once per frame: it tells the materials where the camera is.
    void add_to(bytee::render::Frame& frame, bytee::render::Assets& assets, bytee::math::Vec3 camera);
};
