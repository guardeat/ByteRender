#pragma once

#include "culling.hpp"
#include "volumes.hpp"

#include <bytee/math/mat.hpp>
#include <bytee/math/vec.hpp>
#include <bytee/render/frame.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace bytee::render::detail {

struct LightShadowSettings {
    std::uint32_t max_maps = 0;
    std::uint32_t resolution = 1024; // texels per side
};

// What a light sees in one direction.
struct LightShadowMap {
    math::Mat4 world_to_shadow; // clip space of the map; nearer to the light is a larger depth
    CullVolume casters;
    float texel_size = 0.0f; // world units, at a distance of 1
};

// The maps of one light, among those of the frame.
struct MapRange {
    std::uint32_t first = 0;
    std::uint32_t count = 0;
};

// Which point and spot lights of a frame cast shadows, and how their maps see the world. They depend on no camera, so
// all views share them.
class LightShadows {
private:
    struct Candidate {
        std::uint32_t light = 0; // point lights of the frame, then its spot lights
        math::Vec3 position;
        float start = 0.0f;
        float range = 0.0f;
        struct Cone {
            math::Vec3 direction;
            float angle = 0.0f; // to each side
        };
        std::optional<Cone> cone; // none: it needs a map for every direction
        float distance = 0.0f;    // to the nearest camera
    };
    struct LightMaps {
        std::uint32_t light = 0;
        Sphere lit;
        MapRange maps;
    };

    std::vector<Candidate> candidates_;
    std::vector<LightMaps> lights_;
    std::vector<LightShadowMap> maps_;
    std::uint32_t left_out_ = 0;

public:
    // `cameras`: what the views see. Lights that reach into none of them get no maps.
    void find(const Frame& frame, std::span<const CullVolume> cameras, const LightShadowSettings& settings);

    // What throws shadows into the maps, in their order.
    void add_casters(Volumes& volumes) const;

    [[nodiscard]] std::span<const LightShadowMap> maps() const noexcept { return maps_; }
    // `light`: point lights of the frame, then its spot lights. An empty range if it casts no shadows.
    [[nodiscard]] MapRange maps_of(std::uint32_t light) const noexcept;
    // Lights that should cast shadows, but there are not enough maps: the farthest ones.
    [[nodiscard]] std::uint32_t left_out() const noexcept { return left_out_; }

private:
    void find_candidates(const Frame& frame, std::span<const CullVolume> cameras);
    void add_maps(const Candidate& light, std::uint32_t resolution);

    [[nodiscard]] static Candidate to_candidate(const PointLight& light) noexcept;
    [[nodiscard]] static Candidate to_candidate(const SpotLight& light) noexcept;
};

} // namespace bytee::render::detail
