#include "grass.hpp"

#include "grass.surface.hpp"
#include "land.hpp"

#include <bytee/math/scalar.hpp>
#include <bytee/render/color.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <random>
#include <span>
#include <utility>

namespace math = bytee::math;
namespace render = bytee::render;

namespace {

constexpr int k_tuft_count = 1'000'000;
constexpr float k_patch_size = 6.0f;

constexpr std::uint32_t k_blades = 6; // of a tuft; grass_vertex.glsl knows it, too

// One object of a level stands for several tufts: it has wider blades, and they stand farther apart. Each level's tufts
// are some of those of the level before.
struct Level {
    std::size_t tufts = 1;
    std::uint32_t joints = 0; // where a blade bends
    float width = 0.0f;
    float spread = 0.0f;
    // Distances from the camera between which its tufts change into those of the next level. A patch changes its level
    // as a whole: between one change and the next there is room for it.
    float change_begin = 0.0f;
    float change_end = 0.0f;
};
constexpr std::array<Level, 4> k_levels{{
    {.tufts = 1, .joints = 2, .width = 0.07f, .spread = 0.16f, .change_begin = 3.0f, .change_end = 11.0f},
    {.tufts = 2, .joints = 1, .width = 0.11f, .spread = 0.24f, .change_begin = 20.0f, .change_end = 34.0f},
    {.tufts = 6, .joints = 0, .width = 0.24f, .spread = 0.45f, .change_begin = 43.0f, .change_end = 72.0f},
    {.tufts = 24, .joints = 0, .width = 0.6f, .spread = 0.9f, .change_begin = 1.0e6f, .change_end = 2.0e6f}, // never
}};

// Blades that lean to all sides, 1 high.
render::MeshData make_tuft(const Level& level) {
    render::MeshData mesh;
    for (std::uint32_t blade = 0; blade < k_blades; ++blade) {
        const float around = static_cast<float>(blade) * 2.4f; // the golden angle: never side by side
        const float out = std::sqrt((static_cast<float>(blade) + 0.5f) / static_cast<float>(k_blades));
        const float size = 1.0f - 0.35f * static_cast<float>(blade * 3 % 5) / 4.0f;
        const math::Vec3 outwards{std::sin(around), 0.0f, std::cos(around)};
        const math::Vec3 across = math::Vec3{outwards.z, 0.0f, -outwards.x} * (level.width * 0.5f);
        const math::Vec3 root = outwards * (out * level.spread);
        const math::Vec3 normal = math::normalize(outwards + math::axis::y * 0.5f);
        const auto first = static_cast<std::uint32_t>(mesh.vertices.size());
        const auto at = [&](float height, float side) {
            const math::Vec3 middle = root + (outwards * (0.45f * height * height) + math::axis::y * height) * size;
            mesh.vertices.push_back({.position = middle + across * (side * (1.0f - height * height)),
                                     .normal = normal,
                                     .uv = {static_cast<float>(blade) * 2.0f + side * 0.5f + 0.5f, 1.0f - height}});
        };
        for (std::uint32_t joint = 0; joint <= level.joints; ++joint) {
            const float height = static_cast<float>(joint) / static_cast<float>(level.joints + 1);
            at(height, -1.0f);
            at(height, 1.0f);
            const std::uint32_t corner = first + joint * 2;
            mesh.indices.insert(mesh.indices.end(), {corner, corner + 1, corner + 2});
            if (joint < level.joints) {
                mesh.indices.insert(mesh.indices.end(), {corner + 1, corner + 3, corner + 2});
            }
        }
        at(1.0f, 0.0f);
    }
    return mesh;
}

// Fresh and dry grass in large patches, and no tuft exactly like the next.
math::Vec4 tint_at(math::Vec2 place, float chance) noexcept {
    const float dry = 0.5f + 0.25f * std::sin(place.x * 0.19f + 2.0f * std::sin(place.y * 0.13f)) +
                      0.25f * std::sin(place.y * 0.31f - place.x * 0.11f);
    const float light = 0.72f + 0.28f * chance;
    return {light * math::lerp(0.5f, 1.0f, dry), light * math::lerp(0.9f, 1.0f, dry),
            light * math::lerp(0.55f, 0.4f, dry), 1.0f};
}

// By patch: row and column.
std::map<std::pair<int, int>, std::vector<render::Object>> plant_tufts() {
    std::mt19937 engine{5}; // NOLINT: the same grass every time
    std::uniform_real_distribution<float> fraction{0.0f, 1.0f};
    std::map<std::pair<int, int>, std::vector<render::Object>> patches;
    for (int planted = 0; planted < k_tuft_count;) {
        const math::Vec2 place =
            (math::Vec2{fraction(engine), fraction(engine)} * 2.0f - math::Vec2{1.0f, 1.0f}) * k_land_reach;
        const float height = land_height_at(place);
        const float grown = math::saturate((height - k_grass_height) * 1.6f + 0.15f); // it thins out to the beach
        if (fraction(engine) >= grown) {
            continue;
        }
        const float size = (0.3f + 0.35f * fraction(engine)) * math::lerp(0.5f, 1.0f, grown);
        const std::pair patch{static_cast<int>(std::floor(place.x / k_patch_size)),
                              static_cast<int>(std::floor(place.y / k_patch_size))};
        patches[patch].push_back(
            {.transform = {.translation = {place.x, height - 0.02f, place.y},
                           .rotation = math::from_axis_angle(math::axis::y, fraction(engine) * math::k_two_pi),
                           .scale = {size, size, size}},
             .tint = tint_at(place, fraction(engine))});
        ++planted;
    }
    return patches;
}

// How the tufts of a level become those of the next: parameters[2] of grass_vertex.glsl.
math::Vec4 change_of(std::size_t level) noexcept {
    const Level& now = k_levels[level];
    const Level& next = k_levels[std::min(level + 1, k_levels.size() - 1)];
    return {now.change_begin, now.change_end, (next.width - now.width) * 0.5f, next.spread - now.spread};
}

// Of how many straight parts the blades of the next level are.
float parts_after(std::size_t level) noexcept {
    return static_cast<float>(k_levels[std::min(level + 1, k_levels.size() - 1)].joints + 1);
}

} // namespace

void Grass::load(bytee::samples::Loader& loader) {
    static_assert(k_levels.size() == k_level_count);
    std::array<render::MeshId, k_level_count> meshes;
    for (std::size_t level = 0; level < k_level_count; ++level) {
        meshes[level] = loader.mesh(make_tuft(k_levels[level]));
        Material& material = materials_[level];
        material.desc = {
            .base_color = render::srgb(0x9CCB3B),
            .roughness = 0.85f,
            .two_sided = true,
            .surface = surfaces::grass,
            .parameters = {{{0.45f, 0.0f, 0.2f, 1.8f}, {}, change_of(level), {parts_after(level), 0.0f, 0.0f, 0.0f}}},
            .max_offset = 1.1f}; // that of a tuft that disappears
        material.id = loader.material(material.desc);
    }
    std::vector<render::Object> shown;
    for (const auto& [_, tufts] : plant_tufts()) {
        Patch& patch = patches_.emplace_back();
        for (const render::Object& tuft : tufts) {
            patch.middle += tuft.transform.translation / static_cast<float>(tufts.size());
        }
        for (const render::Object& tuft : tufts) {
            patch.radius = math::max(patch.radius, math::distance(patch.middle, tuft.transform.translation));
        }
        for (std::size_t level = 0; level < k_level_count; ++level) {
            const std::size_t staying = k_levels[std::min(level + 1, k_level_count - 1)].tufts;
            shown.clear();
            for (std::size_t i = 0; i < tufts.size(); i += k_levels[level].tufts) {
                render::Object& tuft = shown.emplace_back(tufts[i]);
                tuft.mesh = meshes[level];
                tuft.material = materials_[level].id;
                tuft.tint.w = i % staying == 0 ? 1.0f : 0.0f;
            }
            patch.levels[level] = loader.static_group(shown);
        }
    }
}

void Grass::add_to(render::Frame& frame, render::Assets& assets, math::Vec3 camera) {
    for (std::size_t level = 0; level < k_level_count; ++level) {
        Material& material = materials_[level];
        material.desc.parameters[1] = math::extend(camera, k_levels[level].width * 0.5f);
        // It fails only for numbers that make no sense.
        static_cast<void>(assets.set_material(material.id, material.desc));
    }
    for (const Patch& patch : patches_) {
        // The next level takes over when even the nearest tuft has changed into it.
        const float nearest = math::distance(camera, patch.middle) - patch.radius;
        std::size_t level = 0;
        while (level + 1 < k_level_count && nearest >= k_levels[level].change_end) {
            ++level;
        }
        frame.add(patch.levels[level]);
    }
}
