#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace bytee::render {

// What a view showed.
struct ViewReport {
    std::uint32_t objects = 0; // that were drawn; one hidden behind others counts
    std::uint32_t draw_calls = 0;
    std::uint64_t triangles = 0;
    std::uint32_t shadow_draw_calls = 0; // into its shadow maps of the sun
    std::uint64_t shadow_triangles = 0;
};

// What was drawn into the shadow maps of point and spot lights, for all views together.
struct LightShadowReport {
    std::uint32_t maps = 0;
    std::uint32_t draw_calls = 0;
    std::uint64_t triangles = 0;
};

enum class ProblemKind : std::uint8_t {
    UnknownMesh,         // no mesh, or a removed one: the object is not drawn
    UnknownMaterial,     // a removed material: the object is plain grey. Not noticed in static groups
    UnknownStaticGroup,  // a removed group: nothing of it is drawn
    UnknownSkyTexture,   // a removed texture: the sky is computed
    InvalidTransform,    // not a number, or infinite, also of a joint: the object is not drawn
    TooManyLights,       // more than 1024 reach into a view: the farthest are left out
    TooManyLightShadows, // more than RendererDesc::max_light_shadow_maps: the farthest lights shine without shadows
    WrongJointCount,     // posed, but its mesh has no skin or one of more joints: the object is not drawn
};

struct Problem {
    ProblemKind kind = ProblemKind::UnknownMesh;
    std::uint32_t count = 0;
    std::uint64_t first_tag = 0; // of the first object that has it; 0 for what has no tag
};

// What the last draw() consisted of, and what was wrong with its frame.
struct Report {
    std::vector<ViewReport> views;
    LightShadowReport light_shadows;
    std::vector<Problem> problems; // at most one per kind; empty: all is well
};

[[nodiscard]] std::string_view to_string(ProblemKind kind) noexcept;

} // namespace bytee::render
